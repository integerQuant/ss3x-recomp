package main

import (
	"context"
	"errors"
	"net/url"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"time"
)

var requestSteam = addSteamShortcut

func steamRunning(home string) bool {
	dir := filepath.Join(home, ".steam")
	pipe, err := os.Lstat(filepath.Join(dir, "steam.pipe"))
	if err != nil || pipe.Mode()&os.ModeNamedPipe == 0 {
		return false
	}
	raw, err := os.ReadFile(filepath.Join(dir, "steam.pid"))
	if err != nil {
		return false
	}
	pid, err := strconv.ParseInt(strings.TrimSpace(string(raw)), 10, 32)
	return err == nil && pid > 1 && syscall.Kill(int(pid), 0) == nil
}

func steamMarker(path string) error {
	file, err := os.OpenFile(path, os.O_CREATE|os.O_WRONLY|syscall.O_NOFOLLOW|syscall.O_NONBLOCK, 0600)
	if err != nil {
		return err
	}
	defer file.Close()
	info, err := file.Stat()
	if err != nil {
		return err
	}
	stat := info.Sys().(*syscall.Stat_t)
	if !info.Mode().IsRegular() || stat.Uid != uint32(os.Geteuid()) || stat.Nlink != 1 {
		return errors.New("unsafe Steam marker")
	}
	now := syscall.NsecToTimeval(time.Now().UnixNano())
	return syscall.Futimes(int(file.Fd()), []syscall.Timeval{now, now})
}

func addSteamShortcut(ctx context.Context, dest string) error {
	return sendSteamRequest(ctx, dest, "/tmp/addnonsteamgamefile")
}

func sendSteamRequest(ctx context.Context, dest, marker string) error {
	home, err := os.UserHomeDir()
	if err != nil || !steamRunning(home) {
		return errors.New("Open Steam and sign in, then retry.")
	}
	steam, err := exec.LookPath("steam")
	if err != nil || !filepath.IsAbs(steam) {
		return errors.New("Steam launcher unavailable. Add the game manually.")
	}
	path, err := filepath.Abs(filepath.Join(dest, product))
	if err != nil {
		return err
	}
	path, err = filepath.EvalSymlinks(path)
	if err != nil {
		return err
	}
	info, err := os.Stat(path)
	if err != nil || !info.Mode().IsRegular() || info.Mode().Perm()&0111 == 0 {
		return errors.New("The installed game executable is unavailable.")
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	if err = steamMarker(marker); err != nil {
		return errors.New("Could not prepare the Steam request. Add the game manually.")
	}
	ctx, cancel := context.WithTimeout(ctx, 10*time.Second)
	defer cancel()
	encoded := strings.ReplaceAll(url.QueryEscape(path), "+", "%20")
	cmd := exec.CommandContext(ctx, steam, "steam://addnonsteamgame/"+encoded)
	cmd.Dir = home
	if err = cmd.Run(); err != nil {
		return errors.New("Check your Steam library before retrying.")
	}
	return nil
}
