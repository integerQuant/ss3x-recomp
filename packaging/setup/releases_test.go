package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"time"
)

type releaseTransport func(*http.Request) (*http.Response, error)

func (f releaseTransport) RoundTrip(r *http.Request) (*http.Response, error) { return f(r) }

func releaseResponse(data []byte) *http.Response {
	return &http.Response{StatusCode: 200, Header: http.Header{}, Body: io.NopCloser(bytes.NewReader(data))}
}

func sampleRelease(data []byte) githubRelease {
	const tag = "v10.12.0"
	return githubRelease{Tag: tag, Assets: []releaseAsset{{
		Name: setupName(), State: "uploaded", Size: int64(len(data)), Digest: fmt.Sprintf("sha256:%x", sha256.Sum256(data)), URL: releaseURL + "download/" + tag + "/" + setupName(),
	}}}
}

func TestStableSetup(t *testing.T) {
	r := sampleRelease([]byte("contents"))
	for _, current := range []string{"9.19.0", "10.9.12", "10.11.99"} {
		if v, err := r.selectSetup(current); err != nil || v.tag != r.Tag {
			t.Fatal(current, v, err)
		}
	}
	for _, current := range []string{"10.12.0", "10.12.1", "11.0.0"} {
		if v, err := r.selectSetup(current); err != nil || v.tag != "" {
			t.Fatal(current, v, err)
		}
	}
	for _, tag := range []string{"", "v2", "2.3.4", "v01.0.0", "v2.3.1-rc", "v2.3.4+x", "v2.3.4/path", "v2.3.4.0", "v2.3.4294967296"} {
		if _, err := versionParts(tag); err == nil {
			t.Fatal(tag)
		}
	}
	for i, alter := range []func(*githubRelease){
		func(r *githubRelease) { r.Draft = true }, func(r *githubRelease) { r.Prerelease = true },
		func(r *githubRelease) { r.Assets = nil }, func(r *githubRelease) { r.Assets = append(r.Assets, r.Assets[0]) },
		func(r *githubRelease) { r.Assets[0].State = "new" }, func(r *githubRelease) { r.Assets[0].Name = "other.exe" },
		func(r *githubRelease) {
			r.Assets[0].URL = "https://github.com/other/repo/releases/download/" + r.Tag + "/" + setupName()
		},
		func(r *githubRelease) { r.Assets[0].Digest = "" }, func(r *githubRelease) { r.Assets[0].Digest = "sha256:bad" },
		func(r *githubRelease) { r.Assets[0].Size = 0 }, func(r *githubRelease) { r.Assets[0].Size = maxInstallerSize + 1 },
	} {
		r := sampleRelease([]byte("contents"))
		alter(&r)
		if _, err := r.selectSetup("0.1.0"); err == nil {
			t.Fatal(i)
		}
	}
}

func TestReleaseRedirects(t *testing.T) {
	for _, dst := range []string{"https://other.invalid/file", "http://release-assets.githubusercontent.com/file", "https://release-assets.githubusercontent.com.other.invalid/", "https://user@release-assets.githubusercontent.com/file", "https://release-assets.githubusercontent.com/file"} {
		for _, start := range []string{latestURL, releaseURL + "download/v1.1.1/" + setupName()} {
			calls := 0
			client := releaseClient{releaseTransport(func(r *http.Request) (*http.Response, error) {
				calls++
				resp := releaseResponse(nil)
				if calls == 1 {
					resp.StatusCode = 302
					resp.Header.Set("Location", dst)
				}
				return resp, nil
			})}
			body, err := client.get(context.Background(), start, time.Second)
			if err == nil {
				body.Close()
			}
			allowed := start != latestURL && dst == "https://release-assets.githubusercontent.com/file"
			if (err == nil) != allowed || (calls == 2) != allowed {
				t.Fatal(start, dst, err, calls)
			}
		}
	}
}

func currentSetup(t *testing.T) setupFile {
	t.Helper()
	path := filepath.Join(t.TempDir(), setupName())
	if err := os.WriteFile(path, []byte("old setup"), 0700); err != nil {
		t.Fatal(err)
	}
	f, err := openSetup(path)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { f.Close() })
	info, err := f.Stat()
	if err != nil {
		t.Fatal(err)
	}
	return setupFile{path, info, false}
}

func TestSetupReplacement(t *testing.T) {
	data, err := os.ReadFile(testBundle(t).Name())
	if err != nil {
		t.Fatal(err)
	}
	for _, mode := range []string{"classic", "private", "collision", "truncated", "excess", "corrupt", "cancel", "moved", "no payload", "private payload"} {
		t.Run(mode, func(t *testing.T) {
			current := currentSetup(t)
			current.private = mode == "private" || mode == "collision"
			ctx, cancel := context.WithCancel(context.Background())
			defer cancel()
			body := bytes.Clone(data)
			if mode == "no payload" {
				body = []byte("invalid")
			}
			if mode == "private payload" {
				body, err = os.ReadFile(testBundle(t, setupFont).Name())
				if err != nil {
					t.Fatal(err)
				}
			}
			r := sampleRelease(body)
			metadata, err := json.Marshal(r)
			if err != nil {
				t.Fatal(err)
			}
			calls := 0
			client := releaseClient{releaseTransport(func(req *http.Request) (*http.Response, error) {
				calls++
				switch req.URL.String() {
				case latestURL:
					return releaseResponse(metadata), nil
				case r.Assets[0].URL:
					return releaseResponse(body), nil
				}
				t.Fatal(req.URL)
				return nil, errors.New("unexpected url")
			})}
			next, err := client.check(ctx)
			if err != nil || calls != 1 || next.tag != r.Tag {
				t.Fatal(next, err)
			}
			switch mode {
			case "cancel":
				cancel()
			case "corrupt":
				body[0] ^= 1
			case "excess":
				body = append(body, 0)
			case "truncated":
				body = body[:len(body)-1]
			case "moved":
				current.info = currentSetup(t).info
			case "collision":
				if _, err = client.replace(ctx, current, next); err != nil {
					t.Fatal(err)
				}
			}
			path, err := client.replace(ctx, current, next)
			if mode == "classic" || mode == "private" {
				if err != nil || calls != 2 {
					t.Fatal(path, err, calls)
				}
				got, err := os.ReadFile(path)
				if err != nil || !bytes.Equal(got, data) || (path == current.path) == current.private {
					t.Fatal(path, err)
				}
				info, err := os.Stat(path)
				if err != nil || runtime.GOOS == "linux" && info.Mode().Perm() != 0700 {
					t.Fatal(info, err)
				}
			} else if err == nil {
				t.Fatal("accepted invalid update")
			}
			if mode != "classic" {
				expect(t, filepath.Dir(current.path), setupName(), "old setup")
			}
			stages, _ := filepath.Glob(filepath.Join(filepath.Dir(current.path), ".ss3x-setup-*"))
			if len(stages) != 0 {
				t.Fatal(stages)
			}
		})
	}
}

func TestSetupCheckWizard(t *testing.T) {
	for _, mode := range []string{"update", "current", "error", "cancel", "close"} {
		s := setup{}
		s.choice.media = "game.iso"
		s.move(disc)
		s.client.transport = releaseTransport(func(r *http.Request) (*http.Response, error) {
			if r.URL.String() != latestURL {
				return nil, errors.New("unexpected download")
			}
			switch mode {
			case "cancel", "close":
				<-r.Context().Done()
				return nil, r.Context().Err()
			case "error":
				return releaseResponse([]byte(strings.Repeat("x", 1<<20+1))), nil
			case "current":
				return releaseResponse([]byte(`{"tag_name":"v0.0.0"}`)), nil
			}
			data, _ := json.Marshal(sampleRelease([]byte("candidate")))
			return releaseResponse(data), nil
		})
		s.activate(s.hit(585, 530))
		if s.page != setupUpdate || s.focus != cancel {
			t.Fatal(mode)
		}
		if mode == "cancel" {
			s.key(27, false)
		}
		if mode == "close" {
			s.close()
		}
		deadline := time.Now().Add(3 * time.Second)
		for !s.update() {
			if time.Now().After(deadline) {
				t.Fatal("stalled")
			}
			time.Sleep(time.Millisecond)
		}
		switch mode {
		case "close":
			if !s.done {
				t.Fatal(mode)
			}
		case "cancel", "error":
			if s.page != disc || (s.message != "") != (mode == "error") {
				t.Fatal(mode, s.message)
			}
		default:
			if s.page != setupUpdate || (s.focus == next) != (mode == "update") {
				t.Fatal(mode)
			}
			s.key(27, false)
			if s.page != disc || s.choice.media != "game.iso" {
				t.Fatal(mode)
			}
		}
	}
}

func TestSetupUpdatePanels(t *testing.T) {
	canvas, err := newCanvas(bundle{})
	if err != nil {
		t.Fatal(err)
	}
	defer canvas.close()
	s := setup{}
	s.move(disc)
	canvas.paint(&s)
	s.move(setupUpdate)
	canvas.paint(&s)
	s.fetch = make(chan releaseResult)
	canvas.paint(&s)
	s.available = availableSetup{tag: "v1.2.3", asset: releaseAsset{Size: 32 << 20}}
	canvas.paint(&s)
	s.stopping = true
	canvas.paint(&s)
	s.fetch = nil
	s.stopping = false
	if s.hit(815, 528) != next {
		t.Fatal("missing update confirmation")
	}
	canvas.paint(&s)
	s.bundle.remix = true
	canvas.paint(&s)
}
