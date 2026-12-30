package main

import (
	"archive/zip"
	"context"
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"slices"
	"strings"
)

func verifyPayload(path string) error {
	z, err := zip.OpenReader(path)
	if err != nil {
		return errors.New("release has no valid installer payload")
	}
	b, err := validateBundle(z.File)
	if err = errors.Join(err, z.Close()); err != nil {
		return err
	}
	if b.remix || slices.ContainsFunc(b.files, func(f *zip.File) bool { return f.Name == setupFont }) {
		return errors.New("expected a Classic installer")
	}
	return os.Chmod(path, 0700)
}

func (c releaseClient) replace(ctx context.Context, current setupFile, next availableSetup) (string, error) {
	dir := filepath.Dir(current.path)
	space, err := freeSpace(dir)
	if err != nil {
		return "", err
	}
	if space < uint64(next.asset.Size) {
		return "", errors.New("not enough space beside Setup")
	}
	stage, err := os.MkdirTemp(dir, ".ss3x-setup-")
	if err != nil {
		return "", errors.New("move Setup to a writable folder and try again")
	}
	defer os.Remove(stage)
	file := filepath.Join(stage, setupName())
	defer os.Remove(file)
	if err = c.download(ctx, next.asset, file); err != nil {
		return "", err
	}
	if err = verifyPayload(file); err != nil {
		return "", err
	}
	if err = ctx.Err(); err != nil {
		return "", err
	}
	if current.private {
		name := strings.TrimSuffix(setupName(), filepath.Ext(setupName())) + "-" + next.tag + filepath.Ext(setupName())
		dest := filepath.Join(dir, name)
		if err = publish(file, dest); err != nil {
			return "", err
		}
		return dest, nil
	}
	info, err := os.Lstat(current.path)
	if err != nil || !info.Mode().IsRegular() || !os.SameFile(current.info, info) {
		return "", errors.New("Setup changed during the download. Reopen it and retry")
	}
	if err = replaceSetup(file, current.path); err != nil {
		return "", err
	}
	return current.path, nil
}

func launchSetup(path string) error {
	cmd := exec.Command(path)
	cmd.Dir = filepath.Dir(path)
	if err := cmd.Start(); err != nil {
		return err
	}
	return cmd.Process.Release()
}
