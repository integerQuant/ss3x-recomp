package main

import (
	"context"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"unsafe"
)

func systemFile(name string) (string, error) {
	var dir [syscall.MAX_PATH]uint16
	n, _, err := syscall.NewLazyDLL("kernel32.dll").NewProc("GetSystemDirectoryW").Call(uintptr(unsafe.Pointer(&dir[0])), uintptr(len(dir)))
	if n == 0 {
		return "", err
	}
	if n >= uintptr(len(dir)) {
		return "", errors.New("Windows system directory path is too long")
	}
	return filepath.Join(syscall.UTF16ToString(dir[:n]), name), nil
}

func validateMSI(path, tag string) error {
	dll, err := systemFile("msi.dll")
	if err != nil {
		return err
	}
	lib := syscall.NewLazyDLL(dll)
	closeHandle := lib.NewProc("MsiCloseHandle")
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	var db, view uint32
	filename := wide(path)
	rc, _, _ := lib.NewProc("MsiOpenDatabaseW").Call(uintptr(unsafe.Pointer(filename)), 0, uintptr(unsafe.Pointer(&db)))
	runtime.KeepAlive(filename)
	if rc != 0 {
		return fmt.Errorf("cannot read Windows Installer database (%d)", rc)
	}
	defer closeHandle.Call(uintptr(db))
	query := wide("SELECT `Property`, `Value` FROM `Property`")
	rc, _, _ = lib.NewProc("MsiDatabaseOpenViewW").Call(uintptr(db), uintptr(unsafe.Pointer(query)), uintptr(unsafe.Pointer(&view)))
	runtime.KeepAlive(query)
	if rc != 0 {
		return fmt.Errorf("cannot open installer properties (%d)", rc)
	}
	defer closeHandle.Call(uintptr(view))
	rc, _, _ = lib.NewProc("MsiViewExecute").Call(uintptr(view), 0)
	if rc != 0 {
		return fmt.Errorf("cannot query installer properties (%d)", rc)
	}
	expected := map[string]string{"ProductName": "SS3X-Recomp", "UpgradeCode": "{EC367BD7-ED34-4A17-8D4F-066860B70093}", "ProductVersion": strings.TrimPrefix(tag, "v")}
	fetch := lib.NewProc("MsiViewFetch")
	read := lib.NewProc("MsiRecordGetStringW")
	field := func(record uint32, index uintptr) string {
		var buf [128]uint16
		size := uint32(len(buf))
		rc, _, _ := read.Call(uintptr(record), index, uintptr(unsafe.Pointer(&buf[0])), uintptr(unsafe.Pointer(&size)))
		if rc != 0 {
			return ""
		}
		return syscall.UTF16ToString(buf[:])
	}
	for len(expected) > 0 {
		var record uint32
		rc, _, _ = fetch.Call(uintptr(view), uintptr(unsafe.Pointer(&record)))
		if rc != 0 {
			return errors.New("installer is missing required SS3X-Recomp properties")
		}
		name := field(record, 1)
		value, ok := expected[name]
		actual := field(record, 2)
		closeHandle.Call(uintptr(record))
		if ok && actual != value {
			return fmt.Errorf("unexpected installer %s for SS3X-Recomp %s", name, tag)
		}
		delete(expected, name)
	}
	return nil
}

func (c releaseClient) stageMSI(ctx context.Context, next availableSetup) (string, error) {
	base, err := os.UserCacheDir()
	if err != nil {
		return "", err
	}
	dir := filepath.Join(base, "SS3X-Recomp Updates")
	if ok, err := plain(dir, true); err != nil {
		return "", err
	} else if !ok {
		if err = os.Mkdir(dir, 0700); err != nil {
			return "", err
		}
	}
	return c.cacheMSI(ctx, next, dir)
}

func (c releaseClient) cacheMSI(ctx context.Context, next availableSetup, dir string) (string, error) {
	if err := ctx.Err(); err != nil {
		return "", err
	}
	version, err := versionParts(next.tag)
	if err != nil || version[0] > 255 || version[1] > 255 || version[2] > 65535 {
		return "", errors.New("invalid Windows Installer version")
	}
	path := filepath.Join(dir, product+"-"+next.tag+"-x64.msi")
	if ok, err := plain(path, false); err != nil {
		return "", err
	} else if ok {
		info, err := os.Stat(path)
		if err != nil {
			return "", err
		}
		if info.Size() != next.asset.Size {
			return "", fmt.Errorf("unexpected cached installer size. Move it aside and try again\n\n%s", path)
		}
		digest, err := fileDigest(ctx, path)
		if err != nil {
			return "", err
		}
		if "sha256:"+digest != next.asset.Digest {
			return "", fmt.Errorf("cached installer changed. Move it aside and try again\n\n%s", path)
		}
		if err = validateMSI(path, next.tag); err != nil {
			return "", err
		}
		return path, ctx.Err()
	}
	space, err := freeSpace(dir)
	if err != nil {
		return "", err
	}
	if space < uint64(next.asset.Size) {
		return "", errors.New("insufficient disk space for the installer download")
	}
	temp, err := os.MkdirTemp(dir, ".download-")
	if err != nil {
		return "", err
	}
	defer os.Remove(temp)
	file := filepath.Join(temp, setupName())
	defer os.Remove(file)
	if err = c.download(ctx, next.asset, file); err != nil {
		return "", err
	}
	if err = validateMSI(file, next.tag); err != nil {
		return "", err
	}
	if err = ctx.Err(); err != nil {
		return "", err
	}
	if err = publish(file, path); err != nil {
		return "", err
	}
	return path, nil
}

func launchSetup(path string) error {
	exe, err := systemFile("msiexec.exe")
	if err != nil {
		return err
	}
	cmd := exec.Command(exe, "/i", path)
	cmd.Dir = filepath.Dir(exe)
	if err = cmd.Start(); err != nil {
		return fmt.Errorf("open the verified installer manually\n\n%s\n\n%w", path, err)
	}
	return cmd.Process.Release()
}
