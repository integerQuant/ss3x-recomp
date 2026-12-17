package main

import (
	"context"
	"crypto/sha256"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"runtime"
	"strings"
)

const release = "0.3.4"
const receipt = "ss3x-install.json"
const pending = ".ss3x-update"

type manifest struct {
	Format            int
	Version, Platform string
	Files             map[string]string
}

func (b bundle) runtimeNames() []string {
	names := []string{product + suffix}
	for _, entry := range b.files {
		name := entry.Name
		if !installEntry(name, false) || name == product+suffix || name == "ssx3_import"+suffix || name == "ssx3_check"+suffix {
			continue
		}
		names = append(names, name)
	}
	return names
}

func fileDigest(ctx context.Context, path string) (string, error) {
	f, err := os.Open(path)
	if err != nil {
		return "", err
	}
	defer f.Close()
	h := sha256.New()
	if _, err = io.Copy(h, cancellableReader{ctx, f}); err != nil {
		return "", err
	}
	return fmt.Sprintf("%x", h.Sum(nil)), nil
}

func (b bundle) writeManifest(ctx context.Context, root string) error {
	m := manifest{1, release, runtime.GOOS, map[string]string{}}
	for _, name := range b.runtimeNames() {
		digest, err := fileDigest(ctx, filepath.Join(root, name))
		if err != nil {
			return err
		}
		m.Files[name] = digest
	}
	data, err := json.MarshalIndent(m, "", "  ")
	if err != nil {
		return err
	}
	return os.WriteFile(filepath.Join(root, receipt), data, 0600)
}

func plain(path string, dir bool) (bool, error) {
	info, err := os.Lstat(path)
	if errors.Is(err, os.ErrNotExist) {
		return false, nil
	}
	if err != nil {
		return false, err
	}
	if (dir && !info.IsDir()) || (!dir && !info.Mode().IsRegular()) {
		return false, fmt.Errorf("unexpected file type or link at %s", path)
	}
	return true, nil
}

func existingFolder(dest string) (string, error) {
	if dest == "" {
		return "", errors.New("choose the installed game folder")
	}
	root, err := filepath.Abs(dest)
	if err != nil {
		return "", err
	}
	for _, dir := range []string{"", "data", "userdata"} {
		path := filepath.Join(root, dir)
		if ok, err := plain(path, true); err != nil {
			return "", err
		} else if !ok {
			return "", errors.New("select the game folder containing portable.txt, data and userdata")
		}
	}
	for _, file := range []string{"portable.txt", "data/ssx3.pak"} {
		if ok, err := plain(filepath.Join(root, file), false); err != nil {
			return "", err
		} else if !ok {
			return "", fmt.Errorf("missing %s in the portable game folder", file)
		}
	}
	pak, err := os.Open(filepath.Join(root, "data", "ssx3.pak"))
	if err != nil {
		return "", err
	}
	var magic [8]byte
	_, err = io.ReadFull(pak, magic[:])
	pak.Close()
	if err != nil || string(magic[:]) != "SSX3PAK1" {
		return "", errors.New("the installed game package is missing or damaged")
	}
	if _, err = plain(filepath.Join(root, "userdata", "instance.lock"), false); err != nil {
		return "", err
	}
	interrupted, err := plain(filepath.Join(root, pending), true)
	if err != nil {
		return "", err
	}
	exe, err := plain(filepath.Join(root, product+suffix), false)
	if err != nil {
		return "", err
	}
	if !interrupted && !exe {
		return "", fmt.Errorf("select the folder with %s", product+suffix)
	}
	return root, nil
}

func (b bundle) updateBytes() uint64 { return b.requiredBytes(false) - packageBytes }

func (b bundle) updateDestination(dest string) (string, error) {
	root, err := existingFolder(dest)
	if err != nil {
		return "", err
	}
	space, err := freeSpace(root)
	if err != nil {
		return "", err
	}
	if space < b.updateBytes() {
		return "", fmt.Errorf("update needs %d MiB free", (b.updateBytes()+(1<<20)-1)>>20)
	}
	return root, nil
}

func checkedFile(root, name string) (bool, error) {
	dir := root
	parts := strings.Split(name, "/")
	for _, component := range parts[:len(parts)-1] {
		dir = filepath.Join(dir, component)
		if ok, err := plain(dir, true); err != nil || !ok {
			return false, err
		}
	}
	return plain(filepath.Join(root, name), false)
}

func moveFile(from, to, name string) error {
	target := filepath.Join(to, name)
	if err := os.MkdirAll(filepath.Dir(target), 0700); err != nil {
		return err
	}
	return publish(filepath.Join(from, name), target)
}

type change struct {
	Name    string
	Existed bool
}

func (b bundle) plan(root string) ([]change, error) {
	var changes []change
	for _, name := range append(b.runtimeNames(), receipt) {
		exists, err := checkedFile(root, name)
		if err != nil {
			return nil, err
		}
		changes = append(changes, change{name, exists})
	}
	return changes, nil
}

func rollback(root, stage string, changes []change) error {
	old, fresh := filepath.Join(stage, "old"), filepath.Join(stage, "new")
	for i := len(changes) - 1; i >= 0; i-- {
		item := changes[i]
		saved, err := checkedFile(old, item.Name)
		if err != nil {
			return err
		}
		if item.Existed && !saved {
			continue
		}
		staged, err := checkedFile(fresh, item.Name)
		if err != nil {
			return err
		}
		if !staged {
			if err = moveFile(root, fresh, item.Name); err != nil {
				return err
			}
		}
		if saved {
			if err = moveFile(old, root, item.Name); err != nil {
				return err
			}
		}
	}
	return nil
}

func (b bundle) recoverUpdate(root string) error {
	stage := filepath.Join(root, pending)
	if ok, err := plain(stage, true); err != nil || !ok {
		return err
	}
	for _, dir := range []string{"old", "new"} {
		if ok, err := plain(filepath.Join(stage, dir), true); !ok || err != nil {
			return errors.New("invalid pending update directory")
		}
	}
	journal := filepath.Join(stage, "plan.json")
	if ok, err := plain(journal, false); !ok || err != nil {
		return errors.New("missing pending update plan")
	}
	data, err := os.ReadFile(journal)
	if err != nil {
		return err
	}
	var changes []change
	names := append(b.runtimeNames(), receipt)
	if json.Unmarshal(data, &changes) != nil || len(changes) != len(names) {
		return errors.New("retry with the installer that started the update")
	}
	for i, item := range changes {
		if item.Name != names[i] {
			return errors.New("retry with the installer that started the update")
		}
		live, err := checkedFile(root, item.Name)
		if err != nil {
			return err
		}
		saved, err := checkedFile(filepath.Join(stage, "old"), item.Name)
		if err != nil {
			return err
		}
		staged, err := checkedFile(filepath.Join(stage, "new"), item.Name)
		if err != nil {
			return err
		}
		if (saved && !item.Existed) || (!saved && item.Existed && (!live || !staged)) || ((saved || !item.Existed) && live == staged) {
			return fmt.Errorf("inconsistent recovery files for %s", item.Name)
		}
	}
	if err = rollback(root, stage, changes); err != nil {
		return err
	}
	archive, err := os.MkdirTemp(root, ".ss3x-recovered-")
	if err != nil {
		return err
	}
	return publish(stage, filepath.Join(archive, "transaction"))
}

func applyUpdate(ctx context.Context, root, stage string, changes []change) error {
	old, fresh := filepath.Join(stage, "old"), filepath.Join(stage, "new")
	for _, item := range changes {
		if err := ctx.Err(); err != nil {
			return err
		}
		if item.Existed {
			if err := moveFile(root, old, item.Name); err != nil {
				return err
			}
		}
	}
	for i := len(changes) - 1; i >= 0; i-- {
		if err := ctx.Err(); err != nil {
			return err
		}
		if err := moveFile(fresh, root, changes[i].Name); err != nil {
			return err
		}
	}
	return nil
}

func (b bundle) updateGame(ctx context.Context, dest string, notify func(phase)) error {
	root, err := existingFolder(dest)
	if err != nil {
		return err
	}
	lock, err := lockGame(filepath.Join(root, "userdata", "instance.lock"))
	if err != nil {
		return fmt.Errorf("close the game and any other installer, then retry: %w", err)
	}
	defer lock.Close()
	if err = b.recoverUpdate(root); err != nil {
		return fmt.Errorf("cannot recover previous update: %w", err)
	}
	if _, err = b.updateDestination(root); err != nil {
		return err
	}
	changes, err := b.plan(root)
	if err != nil {
		return err
	}
	stage, err := os.MkdirTemp(root, ".ss3x-stage-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(stage)
	fresh := filepath.Join(stage, "new")
	notify(unpackRuntime)
	if err = b.unpack(ctx, fresh, false); err != nil {
		return err
	}
	notify(importDisc)
	if _, err = runTool(ctx, fresh, "ssx3_import", "--verify", filepath.Join(root, "data", "ssx3.pak")); err != nil {
		return fmt.Errorf("could not verify the installed game data: %w", err)
	}
	if err = b.writeManifest(ctx, fresh); err != nil {
		return err
	}
	if err = os.Mkdir(filepath.Join(stage, "old"), 0700); err != nil {
		return err
	}
	data, err := json.Marshal(changes)
	if err != nil {
		return err
	}
	if err = os.WriteFile(filepath.Join(stage, "plan.json"), data, 0600); err != nil {
		return err
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	notify(verifyInstall)
	active := filepath.Join(root, pending)
	if err = publish(stage, active); err != nil {
		return err
	}
	err = applyUpdate(ctx, root, active, changes)
	if err == nil {
		err = ctx.Err()
	}
	if err == nil {
		err = publish(active, stage)
	}
	if err != nil {
		if undo := rollback(root, active, changes); undo != nil {
			return fmt.Errorf("retry the update to restore the previous version: %w", errors.Join(err, undo))
		}
		if undo := publish(active, stage); undo != nil {
			return errors.Join(err, undo)
		}
	}
	return err
}
