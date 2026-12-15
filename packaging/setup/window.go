package main

import (
	"encoding/binary"
	"fmt"
	"image"
	"unsafe"

	"github.com/ebitengine/purego"
)

const (
	width       = 960
	height      = 600
	quit        = 0x100
	windowEvent = 0x200
	keyDown     = 0x300
	mouseMotion = 0x400
	mouseDown   = 0x401
	mouseUp     = 0x402
)

type event struct {
	kind uint32
	data [52]byte
}

func (e *event) word(offset int) int32 { return int32(binary.LittleEndian.Uint32(e.data[offset:])) }

type window struct {
	unload                                         func()
	getError                                       func() string
	shutdown                                       func()
	destroyWindow, destroyRenderer, destroyTexture func(uintptr)
	updateTexture                                  func(uintptr, uintptr, unsafe.Pointer, int32) int32
	copyTexture                                    func(uintptr, uintptr, uintptr, uintptr) int32
	present                                        func(uintptr)
	wait                                           func(*event, int32) int32
	handle, renderer, texture                      uintptr
}

func (w *window) close() {
	if w.texture != 0 {
		w.destroyTexture(w.texture)
	}
	if w.renderer != 0 {
		w.destroyRenderer(w.renderer)
	}
	if w.handle != 0 {
		w.destroyWindow(w.handle)
	}
	if w.shutdown != nil {
		w.shutdown()
	}
	w.unload()
}

func (w *window) failure() error { return fmt.Errorf("cannot display setup: %s", w.getError()) }

func openWindow(b bundle) (result *window, err error) {
	lib, unload, err := loadSDL(b)
	if err != nil {
		return nil, err
	}
	w := &window{unload: unload}
	defer func() {
		if fault := recover(); fault != nil {
			err = fmt.Errorf("cannot initialize SDL2: %v", fault)
		}
		if err != nil {
			w.close()
		}
	}()
	var ready func()
	var init func(uint32) int32
	var create func(string, int32, int32, int32, int32, uint32) uintptr
	var renderer func(uintptr, int32, uint32) uintptr
	var size func(uintptr, int32, int32) int32
	var texture func(uintptr, uint32, int32, int32, int32) uintptr
	var hint func(string, string) int32
	for name, dst := range map[string]any{
		"SetMainReady": &ready, "Init": &init, "GetError": &w.getError, "Quit": &w.shutdown,
		"CreateWindow": &create, "DestroyWindow": &w.destroyWindow,
		"CreateRenderer": &renderer, "DestroyRenderer": &w.destroyRenderer,
		"RenderSetLogicalSize": &size, "SetHint": &hint,
		"CreateTexture": &texture, "DestroyTexture": &w.destroyTexture,
		"UpdateTexture": &w.updateTexture, "RenderCopy": &w.copyTexture,
		"RenderPresent": &w.present, "WaitEventTimeout": &w.wait,
	} {
		purego.RegisterLibFunc(dst, lib, "SDL_"+name)
	}
	ready()
	const video = 0x20
	if init(video) != 0 {
		return nil, w.failure()
	}
	const centered = 0x2fff0000
	const highDPI = 0x2000
	w.handle = create(title, centered, centered, width, height, highDPI)
	if w.handle == 0 {
		return nil, w.failure()
	}
	const software = 1
	w.renderer = renderer(w.handle, -1, software)
	if w.renderer == 0 || size(w.renderer, width, height) != 0 {
		return nil, w.failure()
	}
	hint("SDL_RENDER_SCALE_QUALITY", "linear")
	const rgbaBytes = 0x16762004
	w.texture = texture(w.renderer, rgbaBytes, 1, width, height)
	if w.texture == 0 {
		return nil, w.failure()
	}
	return w, nil
}

func (w *window) draw(pic *image.RGBA) error {
	if w.updateTexture(w.texture, 0, unsafe.Pointer(&pic.Pix[0]), int32(pic.Stride)) != 0 || w.copyTexture(w.renderer, w.texture, 0, 0) != 0 {
		return w.failure()
	}
	w.present(w.renderer)
	return nil
}
