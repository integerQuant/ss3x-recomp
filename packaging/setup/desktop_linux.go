package main

import (
	"context"
	"errors"
	"fmt"
	"io"
	"os/exec"
	"strings"
	"syscall"
	"unsafe"
)

const suffix = ""

var dialogs, dbus string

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
		for _, name := range []string{"qdbus6", "qdbus", "qdbus-qt6", "/usr/lib/qt6/bin/qdbus"} {
			if path, err := exec.LookPath(name); err == nil {
				dbus = path
				return nil
			}
		}
	}
	return errors.New("setup needs Zenity or KDialog with qdbus. Alternatively use --media FILE --dest FOLDER [--remix]")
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
		}
		return dialog(label, args...)
	}
	if folder {
		return dialog(label, "--getexistingdirectory", "~")
	}
	return dialog(label, "--getopenfilename", "~", "*.iso *.xiso *.pak *.ISO *.XISO *.PAK")
}

func ask(msg string, yesDefault bool) (bool, error) {
	args := []string{"--yesno", msg}
	if dialogs == "zenity" {
		args = []string{"--question", "--no-markup", "--text", msg, "--ok-label=Yes", "--cancel-label=No"}
		if !yesDefault {
			args = append(args, "--default-cancel")
		}
	} else if !yesDefault {
		choice, err := dialog(title, "--radiolist", msg, "classic", "Classic", "on", "remix", "Remix", "off")
		return choice == "remix", err
	}
	_, err := dialog(title, args...)
	if errors.Is(err, context.Canceled) {
		return false, nil
	}
	return err == nil, err
}

func showError(err error) {
	if dialogs == "zenity" {
		dialog(title, "--error", "--no-markup", "--text", err.Error())
	} else if dialogs == "kdialog" {
		dialog(title, "--error", err.Error())
	}
}

type linuxProgress struct {
	input   io.WriteCloser
	done    chan struct{}
	address []string
}

func startProgress() (progress, error) {
	p := &linuxProgress{}
	if dialogs == "zenity" {
		cmd := exec.Command(dialogs, "--title", title, "--progress", "--pulsate", "--auto-close", "--text=Preparing installation…")
		in, err := cmd.StdinPipe()
		if err != nil {
			return nil, err
		}
		if err = cmd.Start(); err != nil {
			in.Close()
			return nil, err
		}
		p.input = in
		p.done = make(chan struct{})
		go func() { cmd.Wait(); close(p.done) }()
	} else {
		address, err := dialog(title, "--progressbar", "Preparing installation…", "0")
		if err != nil {
			return nil, err
		}
		p.address = strings.Fields(address)
		if len(p.address) != 2 {
			return nil, errors.New("cannot open KDE progress dialog")
		}
		p.call("showCancelButton", "true")
	}
	return p, nil
}

func (p *linuxProgress) call(args ...string) string {
	out, _ := exec.Command(dbus, append(p.address, args...)...).Output()
	return strings.TrimSpace(string(out))
}

func (p *linuxProgress) update(msg string) {
	if p.input != nil {
		fmt.Fprintln(p.input, "# "+msg)
	} else {
		p.call("setLabelText", msg)
	}
}

func (p *linuxProgress) cancelled() bool {
	if p.input == nil {
		return p.call("wasCancelled") == "true"
	}
	select {
	case <-p.done:
		return true
	default:
		return false
	}
}

func (p *linuxProgress) close() {
	if p.input != nil {
		fmt.Fprintln(p.input, "100")
		p.input.Close()
		<-p.done
	} else {
		p.call("close")
	}
}
