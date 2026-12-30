package main

import (
	"context"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"os/signal"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

const product = "ss3x-recomp"
const title = "SS3X-Recomp Setup"

type installedFile struct {
	Name               string
	UncompressedSize64 uint64
	digest             string
	root               string
}

func (f installedFile) Open() (io.ReadCloser, error) {
	return os.Open(filepath.Join(f.root, f.Name))
}

type bundle struct {
	files []installedFile
	remix bool
}

func installed(ctx context.Context, root string) (bundle, error) {
	b := bundle{files: runtimeFiles()}
	for i := range b.files {
		f := &b.files[i]
		f.root = root
		ok, err := checkedFile(root, f.Name)
		if err != nil {
			return bundle{}, err
		}
		if ok {
			digest, err := fileDigest(ctx, filepath.Join(root, f.Name))
			if err != nil {
				return bundle{}, err
			}
			if digest == f.digest {
				continue
			}
		}
		return bundle{}, fmt.Errorf("missing or changed file %s. Repair SS3X-Recomp with the Windows installer", f.Name)
	}
	return b, nil
}

func importISO(ctx context.Context, root, media string, notify func(phase)) error {
	iso, err := filepath.Abs(media)
	if err != nil {
		return err
	}
	if err = validateISO(iso); err != nil {
		return err
	}
	dir := filepath.Join(root, "data")
	if ok, err := plain(dir, true); err != nil {
		return err
	} else if !ok {
		if err = os.Mkdir(dir, 0700); err != nil {
			return err
		}
	}
	dest := filepath.Join(dir, "ssx3.pak")
	if ok, err := plain(dest, false); err != nil {
		return err
	} else if ok {
		return errors.New("game data already exists. Keep the original file and use the game shortcut")
	}
	space, err := freeSpace(dir)
	if err != nil {
		return err
	}
	if space < packageBytes+32*1024*1024 {
		return errors.New("free at least 2.1 GiB on the installation drive")
	}
	stage, err := os.MkdirTemp(dir, ".import-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(stage)
	candidate := filepath.Join(stage, "ssx3.pak")
	notify(importDisc)
	if _, err = runTool(ctx, root, "ssx3_import", iso, candidate); err != nil {
		return err
	}
	notify(verifyInstall)
	report, err := runTool(ctx, root, "ssx3_check", candidate)
	if err != nil {
		return err
	}
	if !strings.Contains(report, "Verified USA package, native tables and user configuration.") {
		return errors.New("could not confirm the imported game and user settings")
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	return publish(candidate, dest)
}

func message(text string, flags uintptr) uintptr {
	result, _, _ := messageBox.Call(0, uintptr(unsafe.Pointer(wide(text))), uintptr(unsafe.Pointer(wide(title))), flags)
	return result
}

func progress(initial string, op func(context.Context, func(phase)) error, labels [3]string) error {
	dialog, err := create(syscall.GUID{Data1: 0xf8383852, Data2: 0xfcd3, Data3: 0x11d1, Data4: [8]byte{0xa6, 0xb9, 0, 0x60, 0x97, 0xdf, 0x5b, 0xd4}},
		syscall.GUID{Data1: 0xebbc7c04, Data2: 0x315e, Data3: 0x11d2, Data4: [8]byte{0xb6, 0x2f, 0, 0x60, 0x97, 0xdf, 0x5b, 0xd4}})
	if err != nil {
		return err
	}
	defer dialog.call(2)
	if err = hresult(dialog.call(3, 0, 0, 0x30, 0)); err != nil {
		return err
	}
	defer dialog.call(4)
	caption := wide(title)
	dialog.call(5, uintptr(unsafe.Pointer(caption)))
	runtime.KeepAlive(caption)
	setLine := func(s string) {
		line := wide(s)
		dialog.call(10, 1, uintptr(unsafe.Pointer(line)), 0, 0)
		runtime.KeepAlive(line)
	}
	setLine(initial)
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	done := make(chan error, 1)
	steps := make(chan phase, 3)
	go func() { done <- op(ctx, func(p phase) { steps <- p }) }()
	ticker := time.NewTicker(150 * time.Millisecond)
	defer ticker.Stop()
	for {
		select {
		case err := <-done:
			return err
		case p := <-steps:
			setLine(labels[p])
		case <-ticker.C:
			if dialog.call(7) != 0 {
				cancel()
			}
		}
	}
}

func checkUpdates() error {
	client := releaseClient{}
	var next availableSetup
	err := progress("Checking GitHub for a newer version", func(ctx context.Context, _ func(phase)) error {
		var err error
		next, err = client.check(ctx)
		return err
	}, [3]string{})
	if err != nil {
		return err
	}
	if next.tag == "" {
		message("SS3X-Recomp v"+release+" is up to date.", 0x40)
		return nil
	}
	prompt := fmt.Sprintf("Update SS3X-Recomp from v%s to %s?\n\nDownload the %.1f MiB MSI from GitHub and open Windows Installer. Close the game first. Your saves and imported game data stay in place.\n\nPortable copies can be updated separately from Start.", release, next.tag, float64(next.asset.Size)/(1<<20))
	if message(prompt, 0x124) != 6 {
		return context.Canceled
	}
	var path string
	err = progress("Downloading and verifying "+next.tag, func(ctx context.Context, _ func(phase)) error {
		var err error
		path, err = client.stageMSI(ctx, next)
		return err
	}, [3]string{})
	if err != nil {
		return err
	}
	return launchSetup(path)
}

func run(root string, args []string) error {
	ctx, cancel := signal.NotifyContext(context.Background(), os.Interrupt)
	defer cancel()
	if len(args) == 1 && args[0] == "--verify" {
		_, err := installed(ctx, root)
		return err
	}
	if len(args) == 2 && args[0] == "--import" {
		if _, err := installed(ctx, root); err != nil {
			return err
		}
		return importISO(ctx, root, args[1], func(phase) {})
	}
	if (len(args) == 2 && args[0] == "--update") || (len(args) == 4 && args[0] == "--media" && args[2] == "--dest") {
		b, err := installed(ctx, root)
		if err != nil {
			return err
		}
		c := choices{dest: args[1], update: true}
		if len(args) == 4 {
			c = choices{media: args[1], dest: args[3]}
		}
		return b.install(ctx, c, func(phase) {})
	}
	if len(args) > 1 {
		return errors.New("invalid setup arguments")
	}
	action := "--setup"
	if len(args) == 1 {
		action = args[0]
	}
	if err := initDesktop(); err != nil {
		return err
	}
	defer ole.NewProc("CoUninitialize").Call()
	if action == "--check-for-updates" {
		return checkUpdates()
	}
	if action == "--portable" || action == "--update" {
		c := choices{update: action == "--update"}
		var err error
		prompt := "Select the portable game folder containing portable.txt"
		labels := updateText
		if !c.update {
			labels = phaseText
			c.media, err = pick(false, "Choose your USA retail Xbox ISO")
			if err != nil {
				return err
			}
			prompt = "Choose the parent folder for your new portable copy"
		}
		c.dest, err = pick(true, prompt)
		if err != nil {
			return err
		}
		verb := "Apply version v" + release + " to this portable copy? Your saves, game data and artwork stay in place."
		if !c.update {
			c.dest = filepath.Join(c.dest, product)
			verb = "Create a new portable copy here?"
		}
		if message(verb+"\n\n"+c.dest, 0x124) != 6 {
			return context.Canceled
		}
		err = progress("Checking installed files", func(ctx context.Context, notify func(phase)) error {
			b, err := installed(ctx, root)
			if err != nil {
				return err
			}
			return b.install(ctx, c, notify)
		}, labels)
		if err == nil {
			message("Your portable game is ready.\n\n"+c.dest, 0x40)
		}
		return err
	}
	if action != "--play" && action != "--setup" {
		return errors.New("unknown setup option")
	}
	ok, err := checkedFile(root, "data/ssx3.pak")
	if err != nil {
		return err
	}
	if !ok {
		iso, err := pick(false, "Import your USA retail Xbox ISO for SS3X-Recomp")
		if err != nil {
			return err
		}
		err = progress("Checking installed files", func(ctx context.Context, notify func(phase)) error {
			if _, err := installed(ctx, root); err != nil {
				return err
			}
			return importISO(ctx, root, iso, notify)
		}, phaseText)
		if err != nil {
			return err
		}
	}
	if action == "--setup" {
		message("Game data is ready. Open SS3X-Recomp from the Start menu to play.", 0x40)
		return nil
	}
	cmd := exec.Command(filepath.Join(root, product+suffix))
	cmd.Dir = root
	if err := cmd.Start(); err != nil {
		return err
	}
	return cmd.Process.Release()
}

func main() {
	runtime.LockOSThread()
	path, err := os.Executable()
	if err == nil {
		err = run(filepath.Dir(path), os.Args[1:])
	}
	if err == nil || errors.Is(err, context.Canceled) {
		return
	}
	if len(os.Args) <= 2 && (len(os.Args) == 1 || os.Args[1] != "--verify") {
		showError(err)
	} else {
		fmt.Fprintln(os.Stderr, err)
	}
	os.Exit(1)
}
