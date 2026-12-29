package main

import (
	"archive/zip"
	"crypto/sha256"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"strconv"
	"strings"
)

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
