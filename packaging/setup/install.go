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

const setupFont = "setup/fefont-v3.ttf"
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
	return validateBundle(archive.File)
}

func validateBundle(files []*zip.File) (bundle, error) {
	b := bundle{files: files}
	seen := map[string]bool{}
	for _, entry := range b.files {
		name := entry.Name
		key := strings.ToLower(name)
		if !fs.ValidPath(name) || !filepath.IsLocal(name) || strings.ContainsAny(name, "\\:") || !entry.Mode().IsRegular() || seen[key] {
			return bundle{}, fmt.Errorf("invalid installer entry %q", name)
		}
		top, _, _ := strings.Cut(key, "/")
		switch top {
		case "data", "userdata", "portable.txt", receipt, pending:
			return bundle{}, fmt.Errorf("reserved installer entry %q", name)
		case "mods":
			if !strings.HasPrefix(name, "mods/remix/") {
				return bundle{}, fmt.Errorf("invalid artwork entry %q", name)
			}
		case "setup":
			if name != setupFont {
				return bundle{}, fmt.Errorf("invalid setup entry %q", name)
			}
		}
		seen[key] = true
		if strings.HasPrefix(name, "mods/remix/") {
			b.remix = true
		}
	}
	for _, name := range []string{product, "ssx3_import", "ssx3_check"} {
		if !seen[strings.ToLower(name+suffix)] {
			return bundle{}, fmt.Errorf("missing %s", name)
		}
	}
	return b, nil
}

type choices struct {
	media, dest          string
	remix, steam, update bool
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

func installEntry(name string, remix bool) bool {
	return name != setupFont && (remix || !strings.HasPrefix(name, "mods/remix/"))
}

func (b bundle) unpack(ctx context.Context, root string, remix bool) error {
	for _, entry := range b.files {
		if !installEntry(entry.Name, remix) {
			continue
		}
		mode := os.FileMode(0600)
		switch entry.Name {
		case product + suffix, "ssx3_import" + suffix, "ssx3_check" + suffix:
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

type phase int

const (
	unpackRuntime phase = iota
	importDisc
	verifyInstall
)

var phaseText = [...]string{"Unpacking game files", "Importing the Xbox ISO", "Verifying game data and settings"}

var updateText = [...]string{"Unpacking the update", "Checking installed game data", "Replacing game files"}

func validateISO(path string) error {
	ext := strings.ToLower(filepath.Ext(path))
	if ext != ".iso" && ext != ".xiso" {
		return errors.New("choose an Xbox ISO file (.iso or .xiso)")
	}
	info, err := os.Lstat(path)
	if err != nil {
		return err
	}
	if !info.Mode().IsRegular() {
		return errors.New("choose a regular Xbox ISO file")
	}
	f, err := os.Open(path)
	if err != nil {
		return err
	}
	defer f.Close()
	var block [2048]byte
	if _, err = f.ReadAt(block[:8], 0); err != nil || string(block[:8]) == "SSX3PAK1" {
		return errors.New("select the original Xbox ISO")
	}
	const magic = "MICROSOFT*XBOX*MEDIA"
	for _, base := range []int64{0, 0xfd90, 0x30600, 0xfd90000, 0x18300000} {
		if _, err = f.ReadAt(block[:], base+32*2048); err == nil && string(block[:20]) == magic && string(block[2028:]) == magic {
			return nil
		}
	}
	return errors.New("no Xbox disc volume found. Choose a USA retail Xbox ISO")
}

func (b bundle) requiredBytes(remix bool) uint64 {
	required := uint64(packageBytes + 32*1024*1024)
	for _, entry := range b.files {
		if installEntry(entry.Name, remix) {
			required += entry.UncompressedSize64
		}
	}
	return required
}

func (b bundle) destination(dest string, remix bool) error {
	if _, err := os.Lstat(dest); err == nil {
		return fmt.Errorf("%s already exists. Choose a different folder", dest)
	} else if !errors.Is(err, os.ErrNotExist) {
		return err
	}
	parent := filepath.Dir(dest)
	space, err := freeSpace(parent)
	if err != nil {
		return err
	}
	required := b.requiredBytes(remix)
	if space < required {
		return fmt.Errorf("not enough free space in %s. Setup needs %.2f GiB", parent, float64(required)/(1<<30))
	}
	return nil
}

func (b bundle) install(ctx context.Context, c choices, notify func(phase)) error {
	if c.update {
		if c.media != "" || c.remix || c.steam {
			return errors.New("update keeps the existing artwork, settings and Steam shortcut. Use --update FOLDER on its own")
		}
		return b.updateGame(ctx, c.dest, notify)
	}
	if c.remix && !b.remix {
		return errors.New("this installer does not include Remix")
	}
	if c.media == "" || c.dest == "" {
		return errors.New("choose an Xbox ISO and a new destination folder")
	}
	dest, err := filepath.Abs(c.dest)
	if err != nil {
		return err
	}
	if err = b.destination(dest, c.remix); err != nil {
		return err
	}
	src, err := filepath.Abs(c.media)
	if err != nil {
		return err
	}
	if err = validateISO(src); err != nil {
		return err
	}
	parent := filepath.Dir(dest)
	stage, err := os.MkdirTemp(parent, ".ssx3-setup-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(stage)
	notify(unpackRuntime)
	if err = b.unpack(ctx, stage, c.remix); err != nil {
		return err
	}
	if err = os.Mkdir(filepath.Join(stage, "data"), 0700); err != nil {
		return err
	}
	notify(importDisc)
	if _, err = runTool(ctx, stage, "ssx3_import", src, filepath.Join(stage, "data", "ssx3.pak")); err != nil {
		return fmt.Errorf("could not import this ISO. Choose the USA retail Xbox disc image of SSX 3.\n%w", err)
	}
	if err = os.WriteFile(filepath.Join(stage, "portable.txt"), nil, 0600); err != nil {
		return err
	}
	style := "classic"
	if c.remix {
		style = "remix"
	}
	config := "[system]\nlanguage = \"auto\"\n\n[audio]\noutput = \"stereo\"\n\n[input]\nrumble = true\n\n[storage]\nbackup_count = 5\nautosave = true\nmanual_slots = 32\n\n[video]\ninterface_style = \"" + style + "\"\n"
	if err = writeFile(ctx, filepath.Join(stage, "userdata", "settings.toml"), strings.NewReader(config), 0600); err != nil {
		return err
	}
	notify(verifyInstall)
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
	if err = b.writeManifest(ctx, stage); err != nil {
		return err
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	return publish(stage, dest)
}
