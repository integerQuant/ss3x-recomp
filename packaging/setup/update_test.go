package main

import (
	"context"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"testing"
)

func put(t *testing.T, root, name, data string) {
	t.Helper()
	path := filepath.Join(root, name)
	if err := os.MkdirAll(filepath.Dir(path), 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(path, []byte(data), 0600); err != nil {
		t.Fatal(err)
	}
}

func expect(t *testing.T, root, name, data string) {
	t.Helper()
	b, err := os.ReadFile(filepath.Join(root, name))
	if err != nil || string(b) != data {
		t.Fatalf("%s: got %q, %v", name, b, err)
	}
}

func TestUpdateGuards(t *testing.T) {
	for _, name := range []string{"data/ssx3.pak", "UserData/save", "portable.txt", receipt, pending + "/old", "mods/local"} {
		if _, err := readBundle(testBundle(t, name)); err == nil {
			t.Fatal(name)
		}
	}
	root := t.TempDir()
	put(t, root, product+suffix, "old")
	put(t, root, "userdata/settings.toml", "custom")
	put(t, root, "data/ssx3.pak", "SSX3PAK1")
	if _, err := existingFolder(root); err == nil {
		t.Fatal("accepted missing portable marker")
	}
	put(t, root, "portable.txt", "")
	if _, err := existingFolder(root); err != nil {
		t.Fatal(err)
	}
	b, err := readBundle(testBundle(t, "lib/runtime", "mods/remix/test", setupFont))
	if err != nil {
		t.Fatal(err)
	}
	if b.updateBytes() >= packageBytes {
		t.Fatal("update budget includes game package")
	}
	lock, err := lockGame(filepath.Join(root, "userdata", "instance.lock"))
	if err != nil {
		t.Fatal(err)
	}
	if err = b.install(context.Background(), choices{dest: root, update: true}, nil); err == nil {
		t.Fatal("accepted locked game")
	}
	if err = lock.Close(); err != nil {
		t.Fatal(err)
	}
	for _, c := range []choices{{media: "game.iso", update: true}, {remix: true, update: true}, {steam: true, update: true}} {
		c.dest = root
		if err = b.install(context.Background(), c, nil); err == nil {
			t.Fatal("mixed install and update")
		}
	}
	if err = os.Symlink(t.TempDir(), filepath.Join(root, "lib")); err == nil {
		if _, err = b.plan(root); err == nil {
			t.Fatal("followed link inside installation")
		}
	}
	expect(t, root, product+suffix, "old")
}

func TestUpdateTransaction(t *testing.T) {
	b, err := readBundle(testBundle(t, "lib/runtime", "lib/added", "mods/remix/test", setupFont))
	if err != nil {
		t.Fatal(err)
	}
	names := b.runtimeNames()
	if len(names) != 3 || names[0] != product+suffix {
		t.Fatal(names)
	}
	for step := 0; step <= 6; step++ {
		root := t.TempDir()
		stage := filepath.Join(root, pending)
		old, fresh := filepath.Join(stage, "old"), filepath.Join(stage, "new")
		if err = os.MkdirAll(old, 0700); err != nil {
			t.Fatal(err)
		}
		for _, name := range []string{product + suffix, "lib/runtime", "userdata/saves/slot", "mods/remix/test", "extra", "data/ssx3.pak"} {
			put(t, root, name, "original")
		}
		for _, name := range names {
			put(t, fresh, name, "new")
		}
		if err = b.writeManifest(context.Background(), fresh); err != nil {
			t.Fatal(err)
		}
		changes, err := b.plan(root)
		if err != nil {
			t.Fatal(err)
		}
		data, err := json.Marshal(changes)
		if err != nil {
			t.Fatal(err)
		}
		put(t, stage, "plan.json", string(data))
		ctx, cancel := context.WithCancel(context.Background())
		cancel()
		if !errors.Is(applyUpdate(ctx, root, stage, changes), context.Canceled) {
			t.Fatal("cancel ignored")
		}
		for i := 0; i < step; i++ {
			if i < 2 {
				err = moveFile(root, old, names[i])
			} else {
				err = moveFile(fresh, root, changes[5-i].Name)
			}
			if err != nil {
				t.Fatal(step, err)
			}
		}
		if err = b.recoverUpdate(root); err != nil {
			t.Fatal(step, err)
		}
		if err = b.recoverUpdate(root); err != nil {
			t.Fatal(err)
		}
		for _, name := range []string{product + suffix, "lib/runtime", "userdata/saves/slot", "mods/remix/test", "extra", "data/ssx3.pak"} {
			expect(t, root, name, "original")
		}
		for _, name := range []string{receipt, "lib/added", pending} {
			if _, err = os.Stat(filepath.Join(root, name)); !os.IsNotExist(err) {
				t.Fatal(step, name, err)
			}
		}
	}
}

func TestUpdateWizard(t *testing.T) {
	s := setup{bundle: bundle{remix: true}}
	s.move(disc)
	s.tab(1)
	if s.focus != upgrade || s.hit(480, 413) != upgrade {
		t.Fatal("missing update option")
	}
	s.choice = choices{update: true, dest: "game"}
	s.move(style)
	if s.focus != next || len(s.buttons()) != 2 {
		t.Fatal("expected review only")
	}
	s.activate(back)
	if s.page != disc || s.choice.update || s.choice.dest != "" || s.focus != upgrade {
		t.Fatal("update leaked into new install")
	}
}
