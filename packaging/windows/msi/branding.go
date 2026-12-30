package main

import (
	"golang.org/x/image/bmp"
	scale "golang.org/x/image/draw"
	"image"
	"image/draw"
	"os"
)

const product = "ss3x-recomp"
const title = "SS3X-Recomp Setup"
const width, height = 960, 600

func save(name string, picture image.Image) {
	file, err := os.Create(name)
	if err != nil {
		panic(err)
	}
	if err = bmp.Encode(file, picture); err != nil {
		panic(err)
	}
	if err = file.Close(); err != nil {
		panic(err)
	}
}

func main() {
	c, err := newCanvas(bundle{})
	if err != nil {
		panic(err)
	}
	defer c.close()
	c.image = c.landscape
	c.box(0, 112, 352, 37, navy)
	const caption = "WINDOWS SETUP   /   x64"
	c.text((352-c.measure(15, caption))/2, 136, 15, white, caption)
	c.box(65, 561, 287, 39, 0x092b4e)
	c.text(73, 577, 13, 0xa4dff6, "CLASSIC   /   v"+os.Args[1])
	dialog := image.NewRGBA(image.Rect(0, 0, 493, 312))
	draw.Draw(dialog, dialog.Bounds(), ink(white), image.Point{}, draw.Src)
	scale.CatmullRom.Scale(dialog, image.Rect(0, 0, 160, 312), c.image, image.Rect(0, 0, 352, 600), draw.Src, nil)
	save("dialog.bmp", dialog)
	banner := image.NewRGBA(image.Rect(0, 0, 493, 58))
	draw.Draw(banner, banner.Bounds(), ink(white), image.Point{}, draw.Src)
	scale.CatmullRom.Scale(banner, image.Rect(394, 0, 493, 58), c.image, image.Rect(0, 160, 352, 366), draw.Src, nil)
	save("banner.bmp", banner)
}
