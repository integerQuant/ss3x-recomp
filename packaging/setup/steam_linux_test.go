package main

import (
	"context"
	"errors"
	"net/url"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"testing"
	"time"
)

func TestSteamRequest(t *testing.T) {
	home := t.TempDir()
	t.Setenv("HOME", home)
	t.Setenv("PATH", home)
	dir := filepath.Join(home, ".steam")
	dest := filepath.Join(home, "Games #1 + 50% & Á")
	for _, path := range []string{dir, dest} {
		if err := os.Mkdir(path, 0700); err != nil {
			t.Fatal(err)
		}
	}
	write := func(path, text string) {
		t.Helper()
		if err := os.WriteFile(path, []byte(text), 0700); err != nil {
			t.Fatal(err)
		}
	}
	launcher := filepath.Join(home, "steam")
	write(launcher, "#!/bin/sh\ntest \"$#\" = 1 && printf '%s' \"$1\" > \"$HOME/request\"\n")
	write(filepath.Join(dest, product), "game")
	marker := filepath.Join(home, "marker")
	ctx := context.Background()
	if err := sendSteamRequest(ctx, dest, marker); err == nil {
		t.Fatal("sent request without Steam")
	}
	if err := syscall.Mkfifo(filepath.Join(dir, "steam.pipe"), 0600); err != nil {
		t.Fatal(err)
	}
	write(filepath.Join(dir, "steam.pid"), strconv.Itoa(os.Getpid()))
	cancelled, cancel := context.WithCancel(ctx)
	cancel()
	if err := sendSteamRequest(cancelled, dest, marker); !errors.Is(err, context.Canceled) {
		t.Fatal(err)
	}
	if _, err := os.Stat(marker); !os.IsNotExist(err) {
		t.Fatal("unexpected marker")
	}
	link := filepath.Join(home, "link")
	if err := os.Symlink(launcher, link); err != nil {
		t.Fatal(err)
	}
	if err := sendSteamRequest(ctx, dest, link); err == nil {
		t.Fatal("followed a marker symlink")
	}
	if err := sendSteamRequest(ctx, dest, marker); err != nil {
		t.Fatal(err)
	}
	got, err := os.ReadFile(filepath.Join(home, "request"))
	prefix := "steam://addnonsteamgame/" + strings.ReplaceAll(url.QueryEscape(home), "+", "%20")
	want := prefix + "%2FGames%20%231%20%2B%2050%25%20%26%20%C3%81%2Fss3x-recomp"
	if err != nil || string(got) != want {
		t.Fatalf("request %q, want %q (%v)", got, want, err)
	}
	write(launcher, "#!/bin/sh\nexit 1\n")
	if err := sendSteamRequest(ctx, dest, marker); err == nil {
		t.Fatal("ignored failed dispatch")
	}
}

func TestSteamWizard(t *testing.T) {
	original := requestSteam
	defer func() { requestSteam = original }()
	calls := 0
	requestSteam = func(ctx context.Context, dest string) error {
		calls++
		if calls == 1 {
			return errors.New("Steam closed")
		}
		return nil
	}
	s := setup{}
	s.move(folder)
	s.tab(1)
	if s.choice.steam || s.focus != toggleSteam || s.hit(450, 410) != toggleSteam {
		t.Fatal("expected unchecked Steam option")
	}
	s.key(32, false)
	s.move(style)
	s.activate(back)
	if !s.choice.steam || s.page != folder {
		t.Fatal("lost Steam choice")
	}
	completeInstall := func(err error) {
		s.move(installing)
		s.stop = func() {}
		s.result = make(chan error, 1)
		s.result <- err
		s.update()
	}
	wait := func() {
		deadline := time.Now().Add(time.Second)
		for s.steamResult != nil {
			if time.Now().After(deadline) {
				t.Fatal("shortcut request did not finish")
			}
			s.update()
			time.Sleep(time.Millisecond)
		}
	}
	completeInstall(context.Canceled)
	if s.page != style || s.steamResult != nil || calls != 0 {
		t.Fatal("sent request on cancellation")
	}
	completeInstall(nil)
	wait()
	if s.page != complete || s.steamErr == nil || s.hit(600, 530) != retrySteam {
		t.Fatal("expected successful install with retry")
	}
	s.activate(retrySteam)
	wait()
	s.activate(retrySteam)
	if calls != 2 || s.steamErr != nil || s.hit(600, 530) != none {
		t.Fatal("retry was not single-use")
	}
	s.move(folder)
	s.activate(toggleSteam)
	completeInstall(nil)
	if calls != 2 || s.choice.steam || s.steamResult != nil {
		t.Fatal("sent request after opt-out")
	}
}
