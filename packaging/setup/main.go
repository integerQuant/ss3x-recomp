package main

import (
	"context"
	"errors"
	"flag"
	"fmt"
	"os"
	"os/signal"
	"path/filepath"
	"runtime"
)

const product = "ss3x-recomp"
const title = product + " Portable Setup"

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
	flag.StringVar(&c.media, "media", "", "USA Xbox disc image (.iso or .xiso)")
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
	if err = b.install(ctx, c, func(p phase) { fmt.Println(phaseText[p]) }); err != nil {
		return err
	}
	fmt.Println("Installed", filepath.Join(c.dest, product+suffix))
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
