package main

import (
	"archive/zip"
	"context"
	"crypto/sha256"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
)

const packageBytes = 2099228875

var payloadHash, payloadSize string

type bundle struct {
	files []*zip.File
	remix bool
}

func readBundle(file *os.File) (bundle, error) {
	size, err := strconv.ParseInt(payloadSize, 10, 64)
	if err != nil || size <= 0 {
		return bundle{}, errors.New("missing installer payload")
	}
	stat, err := file.Stat()
	if err != nil {
		return bundle{}, err
	}
	if stat.Size() <= size {
		return bundle{}, errors.New("incomplete installer")
	}
	r := io.NewSectionReader(file, stat.Size()-size, size)
	digest := sha256.New()
	if _, err = io.Copy(digest, r); err != nil {
		return bundle{}, err
	}
	if fmt.Sprintf("%x", digest.Sum(nil)) != payloadHash {
		return bundle{}, errors.New("installer integrity check failed")
	}
	archive, err := zip.NewReader(r, size)
	if err != nil {
		return bundle{}, err
	}
	b := bundle{files: archive.File}
	seen := map[string]bool{}
	for _, entry := range b.files {
		name := entry.Name
		key := strings.ToLower(name)
		if !fs.ValidPath(name) || !filepath.IsLocal(name) || strings.ContainsAny(name, "\\:") || !entry.Mode().IsRegular() || seen[key] {
			return bundle{}, fmt.Errorf("invalid installer entry %q", name)
		}
		seen[key] = true
		if strings.HasPrefix(name, "mods/remix/") {
			b.remix = true
		}
	}
	for _, name := range []string{"SSX3", "ssx3_import", "ssx3_check"} {
		if !seen[strings.ToLower(name+suffix)] {
			return bundle{}, fmt.Errorf("missing %s", name)
		}
	}
	return b, nil
}

type choices struct {
	media, dest string
	remix       bool
}

type cancellableReader struct {
	ctx context.Context
	r   io.Reader
}

func (r cancellableReader) Read(p []byte) (int, error) {
	if err := r.ctx.Err(); err != nil {
		return 0, err
	}
	return r.r.Read(p)
}

func writeFile(ctx context.Context, name string, src io.Reader, mode os.FileMode) error {
	if err := os.MkdirAll(filepath.Dir(name), 0700); err != nil {
		return err
	}
	dst, err := os.OpenFile(name, os.O_CREATE|os.O_EXCL|os.O_WRONLY, mode)
	if err != nil {
		return err
	}
	_, err = io.Copy(dst, cancellableReader{ctx, src})
	return errors.Join(err, dst.Close())
}

func (b bundle) unpack(ctx context.Context, root string, remix bool) error {
	for _, entry := range b.files {
		if !remix && strings.HasPrefix(entry.Name, "mods/remix/") {
			continue
		}
		mode := os.FileMode(0600)
		switch entry.Name {
		case "SSX3" + suffix, "ssx3_import" + suffix, "ssx3_check" + suffix:
			mode = 0700
		}
		src, err := entry.Open()
		if err != nil {
			return err
		}
		err = writeFile(ctx, filepath.Join(root, entry.Name), src, mode)
		if err = errors.Join(err, src.Close()); err != nil {
			return err
		}
	}
	return nil
}

func runTool(ctx context.Context, root, tool string, args ...string) (string, error) {
	cmd := exec.CommandContext(ctx, filepath.Join(root, tool+suffix), args...)
	cmd.Dir = root
	hideConsole(cmd)
	out, err := cmd.CombinedOutput()
	if ctx.Err() != nil {
		return "", ctx.Err()
	}
	if err != nil {
		return "", fmt.Errorf("%s: %w\n%s", tool, err, strings.TrimSpace(string(out)))
	}
	return string(out), nil
}

func prepareMedia(ctx context.Context, root, src string, notify func(string)) error {
	if err := os.Mkdir(filepath.Join(root, "data"), 0700); err != nil {
		return err
	}
	target := filepath.Join(root, "data", "ssx3.pak")
	source, err := os.Open(src)
	if err != nil {
		return err
	}
	defer source.Close()
	var header [8]byte
	if _, err = io.ReadFull(source, header[:]); err != nil {
		return fmt.Errorf("cannot read game media: %w", err)
	}
	if string(header[:]) == "SSX3PAK1" {
		info, err := source.Stat()
		if err != nil {
			return err
		}
		if info.Size() != packageBytes {
			return errors.New("wrong size for a USA game package")
		}
		notify("Copying your game package…")
		if _, err = source.Seek(0, io.SeekStart); err != nil {
			return err
		}
		return writeFile(ctx, target, source, 0600)
	}
	notify("Importing and checking the USA Xbox disc…")
	if _, err = runTool(ctx, root, "ssx3_import", src, target); err != nil {
		return fmt.Errorf("could not import this disc. Select a USA retail Xbox XISO or an existing ssx3.pak.\n%w", err)
	}
	return nil
}

func (b bundle) install(ctx context.Context, c choices, notify func(string)) error {
	if c.remix && !b.remix {
		return errors.New("this installer does not include Remix")
	}
	if c.media == "" || c.dest == "" {
		return errors.New("choose game media and a new destination folder")
	}
	dest, err := filepath.Abs(c.dest)
	if err != nil {
		return err
	}
	if _, err = os.Lstat(dest); err == nil {
		return fmt.Errorf("%s already exists. Choose a new folder to keep existing files safe", dest)
	} else if !errors.Is(err, os.ErrNotExist) {
		return err
	}
	src, err := filepath.Abs(c.media)
	if err != nil {
		return err
	}
	stat, err := os.Lstat(src)
	if err != nil {
		return err
	}
	if !stat.Mode().IsRegular() {
		return errors.New("select a regular USA XISO or ssx3.pak file")
	}
	parent := filepath.Dir(dest)
	space, err := freeSpace(parent)
	if err != nil {
		return err
	}
	required := uint64(packageBytes + 32*1024*1024)
	for _, entry := range b.files {
		if c.remix || !strings.HasPrefix(entry.Name, "mods/remix/") {
			required += entry.UncompressedSize64
		}
	}
	if space < required {
		return fmt.Errorf("not enough free space in %s. Setup needs %.2f GiB", parent, float64(required)/(1<<30))
	}
	stage, err := os.MkdirTemp(parent, ".ssx3-setup-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(stage)
	notify("Unpacking SSX3 and its runtime libraries…")
	if err = b.unpack(ctx, stage, c.remix); err != nil {
		return err
	}
	if err = prepareMedia(ctx, stage, src, notify); err != nil {
		return err
	}
	if err = os.WriteFile(filepath.Join(stage, "portable.txt"), nil, 0600); err != nil {
		return err
	}
	style := "classic"
	if c.remix {
		style = "remix"
	}
	config := "[system]\nlanguage = \"auto\"\n\n[audio]\noutput = \"stereo\"\n\n[input]\nrumble = true\n\n[storage]\nbackup_count = 5\n\n[video]\ninterface_style = \"" + style + "\"\n"
	if err = writeFile(ctx, filepath.Join(stage, "userdata", "settings.toml"), strings.NewReader(config), 0600); err != nil {
		return err
	}
	notify("Verifying the portable game data and settings…")
	report, err := runTool(ctx, stage, "ssx3_check")
	if err != nil {
		return err
	}
	if !strings.Contains(report, "Verified USA package, native tables and portable configuration.") || !strings.Contains(strings.ToLower(report), "interface style: "+style) {
		return errors.New("the offline check did not confirm portable settings and the selected artwork")
	}
	for _, tool := range []string{"ssx3_import", "ssx3_check"} {
		if err = os.Remove(filepath.Join(stage, tool+suffix)); err != nil {
			return err
		}
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	return publish(stage, dest)
}
