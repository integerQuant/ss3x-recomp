package main

import (
	"context"
	"errors"
	"flag"
	"fmt"
	"os"
	"os/exec"
	"os/signal"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

const title = "SSX3 Portable Setup"

type progress interface {
	update(string)
	cancelled() bool
	close()
}

func interactiveInstall(b bundle, c choices) error {
	p, err := startProgress()
	if err != nil {
		return err
	}
	defer p.close()
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	messages := make(chan string, 8)
	result := make(chan error, 1)
	go func() { result <- b.install(ctx, c, func(text string) { messages <- text }) }()
	timer := time.NewTicker(120 * time.Millisecond)
	defer timer.Stop()
	for {
		select {
		case err := <-result:
			return err
		case msg := <-messages:
			p.update(msg)
		case <-timer.C:
			if p.cancelled() {
				cancel()
			}
		}
	}
}

func wizard(b bundle) error {
	media, err := pick(false, "Choose your SSX3 USA Xbox disc image or ssx3.pak")
	if err != nil {
		return err
	}
	parent, err := pick(true, "Choose where to create the SSX3 folder")
	if err != nil {
		return err
	}
	c := choices{media: media, dest: filepath.Join(parent, "SSX3")}
	style := "Classic"
	if b.remix {
		var size uint64
		for _, entry := range b.files {
			if strings.HasPrefix(entry.Name, "mods/remix/") {
				size += entry.UncompressedSize64
			}
		}
		c.remix, err = ask(fmt.Sprintf("Install Remix artwork?\n\nEnhanced menus, fonts and skies take %.1f MiB of extra space. Classic keeps the original artwork.", float64(size)/(1<<20)), false)
		if err != nil {
			return err
		}
		if c.remix {
			style = "Remix"
		}
	}
	ok, err := ask(fmt.Sprintf("Install SSX3 with %s artwork?\n\n%s\n\nYour original media will stay unchanged.", style, c.dest), true)
	if err != nil || !ok {
		return err
	}
	if err = interactiveInstall(b, c); err != nil {
		return err
	}
	play, err := ask("SSX3 is ready. Keep the whole folder together when moving the game.\n\nPlay now?", true)
	if err != nil || !play {
		return err
	}
	cmd := exec.Command(filepath.Join(c.dest, "SSX3"+suffix))
	cmd.Dir = c.dest
	hideConsole(cmd)
	if err = cmd.Start(); err != nil {
		return err
	}
	return cmd.Process.Release()
}

func run(gui bool) error {
	path, err := os.Executable()
	if err != nil {
		return err
	}
	file, err := os.Open(path)
	if err != nil {
		return err
	}
	defer file.Close()
	b, err := readBundle(file)
	if err != nil {
		return err
	}
	if gui {
		return wizard(b)
	}
	var c choices
	flag.StringVar(&c.media, "media", "", "USA XISO or ssx3.pak")
	flag.StringVar(&c.dest, "dest", "", "new portable folder in an existing directory")
	flag.BoolVar(&c.remix, "remix", false, "install the optional Remix artwork")
	verify := flag.Bool("verify", false, "check installer integrity without installing")
	flag.Parse()
	if flag.NArg() != 0 {
		return errors.New("unexpected argument")
	}
	if *verify {
		fmt.Printf("Verified installer for %s/amd64 (Remix included: %t)\n", runtime.GOOS, b.remix)
		return nil
	}
	ctx, cancel := signal.NotifyContext(context.Background(), os.Interrupt)
	defer cancel()
	if err = b.install(ctx, c, func(s string) { fmt.Println(s) }); err != nil {
		return err
	}
	fmt.Println("Installed", filepath.Join(c.dest, "SSX3"+suffix))
	return nil
}

func main() {
	runtime.LockOSThread()
	gui := len(os.Args) == 1
	if gui {
		if err := initDesktop(); err != nil {
			fmt.Fprintln(os.Stderr, err)
			showError(err)
			os.Exit(1)
		}
	}
	if err := run(gui); err != nil {
		if gui && errors.Is(err, context.Canceled) {
			return
		}
		fmt.Fprintln(os.Stderr, err)
		if gui {
			showError(err)
		}
		os.Exit(1)
	}
}
