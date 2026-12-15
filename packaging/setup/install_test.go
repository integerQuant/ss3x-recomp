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
	"testing"
)

func testBundle(t *testing.T, extra ...string) *os.File {
	t.Helper()
	var buf bytes.Buffer
	z := zip.NewWriter(&buf)
	for _, key := range append([]string{"SSX3" + suffix, "ssx3_import" + suffix, "ssx3_check" + suffix}, extra...) {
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
	for _, name := range []string{"../escape", "/absolute", "a\\b", "C:relative", "ssx3" + suffix} {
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
	b, err := readBundle(testBundle(t, art))
	if err != nil || !b.remix {
		t.Fatal(b, err)
	}
	for _, remix := range []bool{false, true} {
		dir := t.TempDir()
		if err = b.unpack(context.Background(), dir, remix); err != nil {
			t.Fatal(err)
		}
		if _, err = os.Stat(filepath.Join(dir, "SSX3"+suffix)); err != nil {
			t.Fatal(err)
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
