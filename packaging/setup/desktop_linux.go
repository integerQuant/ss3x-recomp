package main

import (
	"context"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"strings"
	"syscall"
	"unsafe"

	"github.com/ebitengine/purego"
)

const suffix = ""

var dialogs string

func freeSpace(path string) (uint64, error) {
	var stat syscall.Statfs_t
	err := syscall.Statfs(path, &stat)
	return stat.Bavail * uint64(stat.Bsize), err
}

func publish(stage, dest string) error {
	src, err := syscall.BytePtrFromString(stage)
	if err != nil {
		return err
	}
	dst, err := syscall.BytePtrFromString(dest)
	if err != nil {
		return err
	}
	const renameat2 = 316
	const cwd = ^uintptr(99)
	const noReplace = 1
	_, _, errno := syscall.Syscall6(renameat2, cwd, uintptr(unsafe.Pointer(src)), cwd, uintptr(unsafe.Pointer(dst)), noReplace, 0)
	if errno != 0 {
		return fmt.Errorf("could not publish %s: %w", dest, errno)
	}
	return nil
}

func hideConsole(cmd *exec.Cmd) {}

func initDesktop() error {
	if _, err := exec.LookPath("zenity"); err == nil {
		dialogs = "zenity"
		return nil
	}
	if _, err := exec.LookPath("kdialog"); err == nil {
		dialogs = "kdialog"
		return nil
	}
	return errors.New("setup needs Zenity or KDialog. Alternatively use --media FILE --dest FOLDER [--remix]")
}

func dialog(label string, args ...string) (string, error) {
	out, err := exec.Command(dialogs, append([]string{"--title", label}, args...)...).Output()
	var exit *exec.ExitError
	if errors.As(err, &exit) && exit.ExitCode() == 1 {
		return "", context.Canceled
	}
	return strings.TrimSuffix(string(out), "\n"), err
}

func pick(folder bool, label string) (string, error) {
	if dialogs == "zenity" {
		args := []string{"--file-selection"}
		if folder {
			args = append(args, "--directory")
		} else {
			args = append(args, "--file-filter=Xbox ISO | *.iso *.xiso *.ISO *.XISO")
		}
		return dialog(label, args...)
	}
	if folder {
		return dialog(label, "--getexistingdirectory", "~")
	}
	return dialog(label, "--getopenfilename", "~", "*.iso *.xiso *.ISO *.XISO")
}

func showError(err error) {
	if dialogs == "zenity" {
		dialog(title, "--error", "--no-markup", "--text", err.Error())
	} else if dialogs == "kdialog" {
		dialog(title, "--error", err.Error())
	}
}

func loadSDL(b bundle) (uintptr, func(), error) {
	lib, err := purego.Dlopen("libSDL2-2.0.so.0", purego.RTLD_NOW|purego.RTLD_LOCAL)
	return lib, func() { purego.Dlclose(lib) }, err
}

func openSetup(path string) (*os.File, error) { return os.Open(path) }
func replaceSetup(src, dest string) error     { return os.Rename(src, dest) }
