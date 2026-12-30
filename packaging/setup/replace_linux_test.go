package main

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"testing"
)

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
				if err != nil || info.Mode().Perm() != 0700 {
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
