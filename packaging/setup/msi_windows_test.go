package main

import (
	"context"
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"testing"
)

func TestWindowsUpdateRejectsInvalidDownloads(t *testing.T) {
	if setupName() != "ss3x-recomp-Setup-Windows-x64.msi" {
		t.Fatal(setupName())
	}
	for _, mode := range []string{"not MSI", "truncated", "oversized", "wrong hash", "cancelled", "bad version"} {
		t.Run(mode, func(t *testing.T) {
			dir := t.TempDir()
			body := []byte("not an installer")
			r := sampleRelease(body)
			next, err := r.selectSetup("0.1.0")
			if err != nil {
				t.Fatal(err)
			}
			ctx, cancel := context.WithCancel(context.Background())
			defer cancel()
			switch mode {
			case "truncated":
				body = body[1:]
			case "oversized":
				body = append(body, 0)
			case "wrong hash":
				body[0] ^= 1
			case "cancelled":
				cancel()
			case "bad version":
				next.tag = "v1.2.65536"
			}
			calls := 0
			client := releaseClient{releaseTransport(func(r *http.Request) (*http.Response, error) { calls++; return releaseResponse(body), nil })}
			_, err = client.cacheMSI(ctx, next, dir)
			if err == nil || (mode == "cancelled" && !errors.Is(err, context.Canceled)) {
				t.Fatal(err)
			}
			if mode == "cancelled" || mode == "bad version" {
				if calls != 0 {
					t.Fatal("unexpected download")
				}
			} else if calls != 1 {
				t.Fatal(calls)
			}
			if entries, err := os.ReadDir(dir); err != nil || len(entries) != 0 {
				t.Fatal(entries, err)
			}
		})
	}
}

func TestWindowsReleaseMSI(t *testing.T) {
	path := os.Getenv("SS3X_TEST_MSI")
	if path == "" {
		t.Skip("requires a staged Windows installer")
	}
	data, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	rel := sampleRelease(data)
	rel.Tag = "v" + release
	rel.Assets[0].URL = releaseURL + "download/" + rel.Tag + "/" + setupName()
	next, err := rel.selectSetup("0.0.0")
	if err != nil {
		t.Fatal(err)
	}
	if err = validateMSI(path, "v0.0.0"); err == nil {
		t.Fatal("accepted the wrong version")
	}
	dir := t.TempDir()
	calls := 0
	client := releaseClient{releaseTransport(func(r *http.Request) (*http.Response, error) {
		calls++
		if r.URL.String() != next.asset.URL {
			t.Fatal(r.URL)
		}
		return releaseResponse(data), nil
	})}
	for i := 0; i < 2; i++ {
		saved, err := client.cacheMSI(context.Background(), next, dir)
		if err != nil {
			t.Fatal(err)
		}
		if filepath.Dir(saved) != dir || filepath.Ext(saved) != ".msi" || calls != 1 {
			t.Fatal(saved, calls)
		}
		if i == 1 {
			data[0] ^= 1
			if err = os.WriteFile(saved, data, 0600); err != nil {
				t.Fatal(err)
			}
			if _, err = client.cacheMSI(context.Background(), next, dir); err == nil || calls != 1 {
				t.Fatal("accepted or overwrote modified installer")
			}
		}
	}
}
