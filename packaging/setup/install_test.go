package main

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/sha256"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

func testBundle(t *testing.T, extra ...string) *os.File {
	t.Helper()
	var buf bytes.Buffer
	z := zip.NewWriter(&buf)
	for _, key := range append([]string{product + suffix, "ssx3_import" + suffix, "ssx3_check" + suffix}, extra...) {
		entry, err := z.Create(key)
		if err != nil {
			t.Fatal(err)
		}
		if _, err := entry.Write([]byte(key)); err != nil {
			t.Fatal(err)
		}
	}
	if err := z.Close(); err != nil {
		t.Fatal(err)
	}
	oldHash, oldSize := payloadHash, payloadSize
	t.Cleanup(func() { payloadHash, payloadSize = oldHash, oldSize })
	payloadHash = fmt.Sprintf("%x", sha256.Sum256(buf.Bytes()))
	payloadSize = strconv.Itoa(buf.Len())
	file, err := os.CreateTemp(t.TempDir(), "setup")
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { file.Close() })
	if _, err = file.Write(append([]byte("loader"), buf.Bytes()...)); err != nil {
		t.Fatal(err)
	}
	return file
}

func TestValidateBundle(t *testing.T) {
	for _, name := range []string{"../escape", "/absolute", "a\\b", "C:relative", strings.ToUpper(product) + suffix} {
		if _, err := readBundle(testBundle(t, name)); err == nil {
			t.Errorf("accepted %q", name)
		}
	}
	file := testBundle(t)
	b, err := readBundle(file)
	if err != nil || b.remix {
		t.Fatal(b, err)
	}
	if err = b.install(context.Background(), choices{remix: true}, nil); err == nil || err.Error() != "this installer does not include Remix" {
		t.Fatal(err)
	}
	payloadHash = "invalid"
	if _, err := readBundle(file); err == nil {
		t.Fatal("accepted wrong checksum")
	}
}

func TestOptionalArtwork(t *testing.T) {
	const art = "mods/remix/ui/test.png"
	b, err := readBundle(testBundle(t, art, setupFont))
	if err != nil || !b.remix {
		t.Fatal(b, err)
	}
	for _, remix := range []bool{false, true} {
		dir := t.TempDir()
		if err = b.unpack(context.Background(), dir, remix); err != nil {
			t.Fatal(err)
		}
		if _, err = os.Stat(filepath.Join(dir, product+suffix)); err != nil {
			t.Fatal(err)
		}
		if _, err = os.Stat(filepath.Join(dir, setupFont)); !errors.Is(err, os.ErrNotExist) {
			t.Fatal("installer font leaked into game folder")
		}
		if _, err = os.Stat(filepath.Join(dir, art)); (remix && err != nil) || (!remix && !errors.Is(err, os.ErrNotExist)) {
			t.Fatal(remix, err)
		}
	}
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if err = b.unpack(ctx, t.TempDir(), true); !errors.Is(err, context.Canceled) {
		t.Fatal(err)
	}
}

func TestPublishNoReplace(t *testing.T) {
	dir := t.TempDir()
	stage := filepath.Join(dir, "stage")
	dest := filepath.Join(dir, "existing")
	for _, path := range []string{stage, dest} {
		if err := os.Mkdir(path, 0700); err != nil {
			t.Fatal(err)
		}
	}
	if err := publish(stage, dest); err == nil {
		t.Fatal("replaced an existing empty directory")
	}
	if err := publish(stage, filepath.Join(dir, "new")); err != nil {
		t.Fatal(err)
	}
}

func TestISOOnly(t *testing.T) {
	dir := t.TempDir()
	for _, name := range []string{"ssx3.pak", "renamed.ISO", "bad.xiso"} {
		path := filepath.Join(dir, name)
		if err := os.WriteFile(path, []byte("SSX3PAK1"), 0600); err != nil {
			t.Fatal(err)
		}
		if err := validateISO(path); err == nil {
			t.Fatal("accepted a game package", name)
		}
	}
	if err := validateISO(dir); err == nil {
		t.Fatal("accepted a folder")
	}
}

func TestWizardNavigation(t *testing.T) {
	s := setup{bundle: bundle{remix: true}}
	s.move(disc)
	if s.focus != browse || s.hit(825, 530) != none {
		t.Fatal("disc choice is required")
	}
	s.move(style)
	if s.choice.remix || s.hit(540, 330) != remix {
		t.Fatal("expected Classic by default and a Remix option")
	}
	s.activate(remix)
	s.key(27, false)
	if s.page != folder || !s.choice.remix {
		t.Fatal("lost choices on back navigation")
	}
	s.move(complete)
	s.key(13, false)
	if !s.done {
		t.Fatal("Enter on completion should close the wizard")
	}
	s = setup{}
	s.move(style)
	if s.focus != next || s.hit(540, 230) != none || s.hit(540, 330) != none {
		t.Fatal("Classic setup should review the install without artwork choices")
	}
	s.tab(1)
	if s.focus != back {
		t.Fatal("expected Back and Install on the review page")
	}
}
