package main

import (
	"archive/zip"
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"runtime"
	"slices"
	"strconv"
	"strings"
	"time"
)

const repository = "integerQuant/ss3x-recomp"
const latestURL = "https://api.github.com/repos/" + repository + "/releases/latest"
const releaseURL = "https://github.com/" + repository + "/releases/"
const maxInstallerSize = 256 << 20

type releaseAsset struct {
	Name, State, Digest string
	Size                int64
	URL                 string `json:"browser_download_url"`
}

type githubRelease struct {
	Tag               string `json:"tag_name"`
	Draft, Prerelease bool
	Assets            []releaseAsset
}

type availableSetup struct {
	tag   string
	asset releaseAsset
}

func setupName() string {
	if runtime.GOOS == "windows" {
		return product + "-Setup-Windows-x64.exe"
	}
	return product + "-Setup-Linux-x64.run"
}

func versionParts(tag string) ([3]uint64, error) {
	var parts [3]uint64
	fields := strings.Split(strings.TrimPrefix(tag, "v"), ".")
	if !strings.HasPrefix(tag, "v") || len(fields) != 3 {
		return parts, errors.New("expected a stable vX.Y.Z release")
	}
	for i, field := range fields {
		v, err := strconv.ParseUint(field, 10, 32)
		if err != nil || strconv.FormatUint(v, 10) != field {
			return parts, errors.New("invalid release version")
		}
		parts[i] = v
	}
	return parts, nil
}

func (r githubRelease) selectSetup(current string) (availableSetup, error) {
	if r.Draft || r.Prerelease || runtime.GOARCH != "amd64" {
		return availableSetup{}, errors.New("expected a stable x64 release")
	}
	latest, err := versionParts(r.Tag)
	if err != nil {
		return availableSetup{}, err
	}
	local, err := versionParts("v" + current)
	if err != nil {
		return availableSetup{}, err
	}
	if slices.Compare(latest[:], local[:]) <= 0 {
		return availableSetup{}, nil
	}
	var next availableSetup
	for _, a := range r.Assets {
		if a.Name != setupName() {
			continue
		}
		hash, ok := strings.CutPrefix(a.Digest, "sha256:")
		raw, err := hex.DecodeString(hash)
		if next.tag != "" || a.State != "uploaded" || a.URL != releaseURL+"download/"+r.Tag+"/"+setupName() ||
			a.Size <= 0 || a.Size > maxInstallerSize || !ok || err != nil || len(raw) != sha256.Size || hash != hex.EncodeToString(raw) {
			return availableSetup{}, errors.New("untrusted or incomplete installer metadata")
		}
		next = availableSetup{r.Tag, a}
	}
	if next.tag == "" {
		return next, errors.New("release has no installer for this platform")
	}
	return next, nil
}

func releaseRedirect(req *http.Request, via []*http.Request) error {
	if len(via) != 1 || via[0].URL.Host != "github.com" || req.URL.Scheme != "https" ||
		req.URL.Host != "release-assets.githubusercontent.com" || req.URL.User != nil {
		return errors.New("unexpected release redirect")
	}
	return nil
}

type releaseClient struct {
	transport http.RoundTripper
}

func (c releaseClient) get(ctx context.Context, url string, timeout time.Duration) (io.ReadCloser, error) {
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, url, nil)
	if err != nil {
		return nil, err
	}
	req.Header.Set("User-Agent", product+"-setup/"+release)
	if url == latestURL {
		req.Header.Set("Accept", "application/vnd.github+json")
	}
	client := http.Client{Transport: c.transport, Timeout: timeout, CheckRedirect: releaseRedirect}
	resp, err := client.Do(req)
	if err != nil {
		if ctx.Err() != nil {
			return nil, ctx.Err()
		}
		return nil, errors.New("could not reach GitHub securely. Check your connection and retry")
	}
	if resp.StatusCode != http.StatusOK {
		resp.Body.Close()
		return nil, fmt.Errorf("GitHub returned HTTP %d. Try again later", resp.StatusCode)
	}
	return resp.Body, nil
}

func (c releaseClient) check(ctx context.Context) (availableSetup, error) {
	body, err := c.get(ctx, latestURL, 15*time.Second)
	if err != nil {
		return availableSetup{}, err
	}
	defer body.Close()
	const limit = 1 << 20
	data, err := io.ReadAll(io.LimitReader(body, limit+1))
	if err != nil {
		return availableSetup{}, err
	}
	var r githubRelease
	if len(data) > limit || json.Unmarshal(data, &r) != nil {
		return availableSetup{}, errors.New("invalid GitHub release information")
	}
	return r.selectSetup(release)
}

func (c releaseClient) download(ctx context.Context, a releaseAsset, path string) error {
	body, err := c.get(ctx, a.URL, 5*time.Minute)
	if err != nil {
		return err
	}
	defer body.Close()
	dst, err := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if err != nil {
		return err
	}
	hash := sha256.New()
	n, err := io.Copy(io.MultiWriter(dst, hash), io.LimitReader(cancellableReader{ctx, body}, a.Size+1))
	if err == nil && (n != a.Size || "sha256:"+hex.EncodeToString(hash.Sum(nil)) != a.Digest) {
		err = errors.New("installer size or SHA-256 mismatch. Kept the original Setup")
	}
	if err == nil {
		err = dst.Sync()
	}
	if err = errors.Join(err, dst.Close()); err != nil {
		return err
	}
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

type setupFile struct {
	path    string
	info    os.FileInfo
	private bool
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

func selfUpdate(ctx context.Context, current setupFile, install bool) error {
	client := releaseClient{}
	next, err := client.check(ctx)
	if err != nil {
		return err
	}
	if next.tag == "" {
		fmt.Println("Setup v" + release + " is up to date.")
		return nil
	}
	fmt.Printf("Setup v%s -> %s (%s)\n", release, next.tag, next.asset.Name)
	if !install {
		return nil
	}
	path, err := client.replace(ctx, current, next)
	if err != nil {
		return err
	}
	fmt.Println("Verified and saved", path)
	return nil
}
