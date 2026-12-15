package main

import (
	"context"
	"errors"
	"fmt"
	"os/exec"
	"runtime"
	"syscall"
	"unsafe"
)

const suffix = ".exe"

var (
	ole        = syscall.NewLazyDLL("ole32.dll")
	messageBox = syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW")
	diskSpace  = syscall.NewLazyDLL("kernel32.dll").NewProc("GetDiskFreeSpaceExW")
)

func wide(s string) *uint16 { p, _ := syscall.UTF16PtrFromString(s); return p }

func freeSpace(path string) (uint64, error) {
	var available uint64
	ok, _, err := diskSpace.Call(uintptr(unsafe.Pointer(wide(path))), uintptr(unsafe.Pointer(&available)), 0, 0)
	if ok == 0 {
		return 0, err
	}
	return available, nil
}

func publish(stage, dest string) error { return syscall.MoveFile(wide(stage), wide(dest)) }

func hideConsole(cmd *exec.Cmd) { cmd.SysProcAttr = &syscall.SysProcAttr{CreationFlags: 0x08000000} }

func hresult(code uintptr) error {
	if uint32(code) == 0x800704c7 {
		return context.Canceled
	}
	if int32(code) < 0 {
		return fmt.Errorf("Windows dialog failed (0x%08x)", uint32(code))
	}
	return nil
}

func initDesktop() error {
	result, _, _ := ole.NewProc("CoInitializeEx").Call(0, 2)
	return hresult(result)
}

func ask(msg string, yesDefault bool) (bool, error) {
	flags := uintptr(0x24)
	if !yesDefault {
		flags |= 0x100
	}
	r, _, err := messageBox.Call(0, uintptr(unsafe.Pointer(wide(msg))), uintptr(unsafe.Pointer(wide(title))), flags)
	if r == 0 {
		return false, err
	}
	return r == 6, nil
}

func showError(err error) {
	messageBox.Call(0, uintptr(unsafe.Pointer(wide(err.Error()))), uintptr(unsafe.Pointer(wide(title))), 0x10)
}

type object struct{ methods *[27]uintptr }

func create(class, iid syscall.GUID) (*object, error) {
	var obj *object
	r, _, _ := ole.NewProc("CoCreateInstance").Call(uintptr(unsafe.Pointer(&class)), 0, 1, uintptr(unsafe.Pointer(&iid)), uintptr(unsafe.Pointer(&obj)))
	return obj, hresult(r)
}

func (o *object) call(index int, args ...uintptr) uintptr {
	r, _, _ := syscall.SyscallN(o.methods[index], append([]uintptr{uintptr(unsafe.Pointer(o))}, args...)...)
	return r
}

func pick(folder bool, label string) (string, error) {
	dialog, err := create(syscall.GUID{Data1: 0xdc1c5a9c, Data2: 0xe88a, Data3: 0x4dde, Data4: [8]byte{0xa5, 0xa1, 0x60, 0xf8, 0x2a, 0x20, 0xae, 0xf7}},
		syscall.GUID{Data1: 0xd57c7288, Data2: 0xd4ad, Data3: 0x4768, Data4: [8]byte{0xbe, 0x02, 0x9d, 0x96, 0x95, 0x32, 0xd9, 0x60}})
	if err != nil {
		return "", err
	}
	defer dialog.call(2)
	options := uintptr(0x8 | 0x40 | 0x800 | 0x02000000)
	if folder {
		options |= 0x20
	} else {
		options |= 0x1000
		filter := [2]*uint16{wide("SSX3 USA disc or package"), wide("*.iso;*.xiso;*.pak")}
		r, _, _ := syscall.SyscallN(dialog.methods[4], uintptr(unsafe.Pointer(dialog)), 1, uintptr(unsafe.Pointer(&filter)))
		err = hresult(r)
		runtime.KeepAlive(filter)
		if err != nil {
			return "", err
		}
	}
	if err = hresult(dialog.call(9, options)); err != nil {
		return "", err
	}
	text := wide(label)
	r, _, _ := syscall.SyscallN(dialog.methods[17], uintptr(unsafe.Pointer(dialog)), uintptr(unsafe.Pointer(text)))
	err = hresult(r)
	runtime.KeepAlive(text)
	if err != nil {
		return "", err
	}
	if err = hresult(dialog.call(3, 0)); err != nil {
		return "", err
	}
	var item *object
	r, _, _ = syscall.SyscallN(dialog.methods[20], uintptr(unsafe.Pointer(dialog)), uintptr(unsafe.Pointer(&item)))
	if err = hresult(r); err != nil {
		return "", err
	}
	defer item.call(2)
	var path *uint16
	r, _, _ = syscall.SyscallN(item.methods[5], uintptr(unsafe.Pointer(item)), 0x80058000, uintptr(unsafe.Pointer(&path)))
	if err = hresult(r); err != nil {
		return "", err
	}
	if path == nil {
		return "", errors.New("no filesystem path selected")
	}
	defer ole.NewProc("CoTaskMemFree").Call(uintptr(unsafe.Pointer(path)))
	length, _, _ := syscall.NewLazyDLL("kernel32.dll").NewProc("lstrlenW").Call(uintptr(unsafe.Pointer(path)))
	return syscall.UTF16ToString(unsafe.Slice(path, length)), nil
}

type windowsProgress struct{ dialog *object }

func startProgress() (progress, error) {
	dialog, err := create(syscall.GUID{Data1: 0xf8383852, Data2: 0xfcd3, Data3: 0x11d1, Data4: [8]byte{0xa6, 0xb9, 0, 0x60, 0x97, 0xdf, 0x5b, 0xd4}},
		syscall.GUID{Data1: 0xebbc7c04, Data2: 0x315e, Data3: 0x11d2, Data4: [8]byte{0xb6, 0x2f, 0, 0x60, 0x97, 0xdf, 0x5b, 0xd4}})
	if err != nil {
		return nil, err
	}
	text := wide(title)
	syscall.SyscallN(dialog.methods[5], uintptr(unsafe.Pointer(dialog)), uintptr(unsafe.Pointer(text)))
	runtime.KeepAlive(text)
	if err = hresult(dialog.call(3, 0, 0, 0x24, 0)); err != nil {
		dialog.call(2)
		return nil, err
	}
	return &windowsProgress{dialog}, nil
}

func (p *windowsProgress) update(msg string) {
	text := wide(msg)
	syscall.SyscallN(p.dialog.methods[10], uintptr(unsafe.Pointer(p.dialog)), 1, uintptr(unsafe.Pointer(text)), 0, 0)
	runtime.KeepAlive(text)
}

func (p *windowsProgress) cancelled() bool { return p.dialog.call(7) != 0 }

func (p *windowsProgress) close() { p.dialog.call(4); p.dialog.call(2) }
