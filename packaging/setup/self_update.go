package main

import (
	"context"
	"fmt"
	"os"
)

type setupFile struct {
	path    string
	info    os.FileInfo
	private bool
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
