package main

import "context"

func (c releaseClient) replace(ctx context.Context, _ setupFile, next availableSetup) (string, error) {
	return c.stageMSI(ctx, next)
}
