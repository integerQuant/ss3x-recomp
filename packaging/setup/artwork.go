package main

import (
	"errors"
	"image"
	"image/color"
	"image/draw"
	"io"
	"math"
	"math/rand"
	"runtime"
	"strings"

	"golang.org/x/image/font"
	"golang.org/x/image/font/gofont/gobold"
	"golang.org/x/image/font/gofont/goregular"
	"golang.org/x/image/font/opentype"
	"golang.org/x/image/math/fixed"
	"golang.org/x/image/vector"
)

const (
	navy   = 0x102c47
	blue   = 0x006b9b
	muted  = 0x49647a
	ice    = 0xe9f6ff
	white  = 0xffffff
	orange = 0xff772e
)

type canvas struct {
	image     *image.RGBA
	landscape *image.RGBA
	faces     map[int]font.Face
}

func (b bundle) frontendFont() ([]byte, error) {
	for _, entry := range b.files {
		if entry.Name != setupFont {
			continue
		}
		if entry.UncompressedSize64 > 1<<20 {
			return nil, errors.New("invalid setup font size")
		}
		src, err := entry.Open()
		if err != nil {
			return nil, err
		}
		defer src.Close()
		return io.ReadAll(src)
	}
	if b.remix {
		return nil, errors.New("missing remastered frontend font")
	}
	return gobold.TTF, nil
}

func newCanvas(b bundle) (*canvas, error) {
	frontend, err := b.frontendFont()
	if err != nil {
		return nil, err
	}
	c := &canvas{image: image.NewRGBA(image.Rect(0, 0, width, height)), faces: make(map[int]font.Face)}
	for _, f := range []struct {
		ttf   []byte
		sizes []int
	}{
		{goregular.TTF, []int{14, 16, 17}}, {frontend, []int{13, 15, 18, 21, 37, 43}},
	} {
		face, err := opentype.Parse(f.ttf)
		if err != nil {
			c.close()
			return nil, err
		}
		for _, size := range f.sizes {
			ff, err := opentype.NewFace(face, &opentype.FaceOptions{Size: float64(size), DPI: 72, Hinting: font.HintingFull})
			if err != nil {
				c.close()
				return nil, err
			}
			c.faces[size] = ff
		}
	}
	c.mountains()
	c.landscape = c.image
	c.image = image.NewRGBA(c.landscape.Bounds())
	return c, nil
}
func (c *canvas) close() {
	for _, f := range c.faces {
		f.Close()
	}
}
func ink(rgb int) *image.Uniform {
	return image.NewUniform(color.RGBA{uint8(rgb >> 16), uint8(rgb >> 8), uint8(rgb), 255})
}
func (c *canvas) box(x, y, w, h, rgb int) {
	draw.Draw(c.image, image.Rect(x, y, x+w, y+h), ink(rgb), image.Point{}, draw.Src)
}
func (c *canvas) text(x, y, size, rgb int, s string) int {
	d := font.Drawer{Dst: c.image, Src: ink(rgb), Face: c.faces[size], Dot: fixed.P(x, y)}
	d.DrawString(s)
	return d.Dot.X.Round()
}
func (c *canvas) measure(size int, s string) int { return font.MeasureString(c.faces[size], s).Ceil() }
func (c *canvas) poly(rgb int, points ...int) {
	l, t, r, b := points[0], points[1], points[0], points[1]
	for i := 2; i < len(points); i += 2 {
		l = min(l, points[i])
		r = max(r, points[i])
		t = min(t, points[i+1])
		b = max(b, points[i+1])
	}
	if l == r || t == b {
		return
	}
	z := vector.NewRasterizer(r-l, b-t)
	z.MoveTo(float32(points[0]-l), float32(points[1]-t))
	for i := 2; i < len(points); i += 2 {
		z.LineTo(float32(points[i]-l), float32(points[i+1]-t))
	}
	z.ClosePath()
	z.Draw(c.image, image.Rect(l, t, r, b), ink(rgb), image.Point{})
}
func (c *canvas) round(x, y, w, h, r, rgb int) {
	z := vector.NewRasterizer(w, h)
	a, b, d := float32(w), float32(h), float32(r)
	z.MoveTo(d, 0)
	z.LineTo(a-d, 0)
	z.QuadTo(a, 0, a, d)
	z.LineTo(a, b-d)
	z.QuadTo(a, b, a-d, b)
	z.LineTo(d, b)
	z.QuadTo(0, b, 0, b-d)
	z.LineTo(0, d)
	z.QuadTo(0, 0, d, 0)
	z.ClosePath()
	z.Draw(c.image, image.Rect(x, y, x+w, y+h), ink(rgb), image.Point{})
}
func (c *canvas) circle(x, y, r, rgb int) {
	z := vector.NewRasterizer(2*r, 2*r)
	a := float32(r)
	k := a * .552285
	z.MoveTo(a, 0)
	z.CubeTo(a+k, 0, 2*a, a-k, 2*a, a)
	z.CubeTo(2*a, a+k, a+k, 2*a, a, 2*a)
	z.CubeTo(a-k, 2*a, 0, a+k, 0, a)
	z.CubeTo(0, a-k, a-k, 0, a, 0)
	z.ClosePath()
	z.Draw(c.image, image.Rect(x-r, y-r, x+r, y+r), ink(rgb), image.Point{})
}

func (c *canvas) mountains() {
	c.box(0, 0, width, height, white)
	const edge = 352
	for y := 0; y < 360; y++ {
		c.box(0, y, edge, 1, ((6+y*22/360)<<16)|((47+y*154/360)<<8)|(90+y*142/360))
	}
	c.poly(0x0c5289, 0, 111, 185, 0, 212, 0, 0, 120)
	c.poly(0x1979ad, 0, 202, 352, 55, 352, 61)
	c.poly(0x1488b9, 0, 245, 352, 94, 352, 137)
	c.poly(0x4ab9d6, 0, 298, 352, 176, 352, 191)
	c.circle(257, 250, 70, 0xff8a39)
	c.circle(257, 250, 60, 0xffac49)
	c.poly(0xffcf70, 195, 222, 322, 220, 322, 224)
	c.poly(0xc7f5ff, 0, 289, 178, 248, 111, 269, 198, 255, 0, 314)
	c.poly(0xb0eafa, 220, 273, 352, 241, 352, 255)
	c.poly(0x8ed6ee, 0, 294, 53, 250, 68, 262, 90, 245, 111, 274, 140, 260, 189, 302, 257, 278, 309, 217, 352, 248, 352, 448, 0, 448)
	c.poly(0xd1f3ff, 256, 282, 309, 217, 293, 251, 308, 238, 280, 275)
	c.poly(0x439dc5, 309, 217, 352, 248, 352, 307, 329, 277, 321, 274, 328, 288, 308, 258, 320, 265)
	c.poly(white, 0, 313, 53, 250, 48, 271, 33, 283, 37, 285, 17, 307)
	c.poly(0xe6fbff, 0, 356, 41, 313, 59, 308, 107, 250, 116, 254, 168, 181, 183, 206, 196, 213, 234, 276, 245, 277, 310, 334, 352, 341, 352, 489, 0, 489)
	c.poly(0x9ae2f7, 12, 351, 94, 278, 75, 306, 107, 278, 81, 317, 131, 279, 97, 337, 55, 353, 84, 327)
	c.poly(0x79cfe9, 168, 181, 144, 241, 156, 234, 126, 273, 131, 252, 103, 283, 125, 245)
	c.poly(0x3389bb, 168, 181, 183, 206, 196, 213, 234, 276, 245, 277, 311, 334, 352, 341, 352, 427, 263, 388, 227, 332, 210, 320, 211, 341, 185, 298, 178, 261, 167, 257, 173, 235, 161, 244)
	c.poly(0x19588c, 168, 181, 178, 228, 191, 245, 222, 307, 194, 280, 208, 315, 185, 285, 173, 235, 161, 244)
	c.poly(0x94ddf3, 182, 208, 193, 215, 210, 247, 196, 234, 204, 256)
	c.poly(0x0f558a, 195, 241, 239, 295, 233, 279, 254, 301, 247, 302, 280, 340, 227, 304)
	c.poly(0xf5fdff, 149, 320, 170, 259, 176, 302, 181, 289, 199, 334, 174, 304, 174, 320, 164, 300)
	c.poly(0x52b6d9, 0, 379, 55, 356, 119, 316, 95, 346, 135, 320, 116, 347, 158, 303, 150, 336, 165, 315, 144, 362, 89, 410, 0, 411)
	c.poly(0x0a4479, 352, 277, 301, 318, 285, 318, 241, 366, 205, 355, 170, 388, 0, 452, 0, 480, 352, 480)
	c.poly(0x71c8e6, 352, 277, 314, 327, 328, 311, 307, 345, 289, 336, 252, 366, 285, 318, 301, 318)
	c.poly(0x176799, 0, 327, 40, 362, 57, 362, 101, 396, 156, 412, 0, 457)
	c.poly(0xccf4ff, 0, 342, 41, 371, 62, 371, 118, 405, 0, 375)
	c.poly(0xf2fdff, 0, 375, 79, 408, 179, 395, 265, 366, 352, 361, 352, 530, 0, 530)
	c.poly(0x8fdcf1, 0, 412, 54, 422, 147, 411, 267, 375, 183, 411, 68, 444, 0, 448)
	c.poly(0x59b7d9, 125, 469, 211, 423, 282, 399, 352, 394, 352, 449)
	c.poly(0x12719e, 0, 470, 116, 445, 202, 448, 352, 414, 352, 600, 0, 600)
	rng := rand.New(rand.NewSource(3))
	for layer := 0; layer < 3; layer++ {
		shade := []int{0x0d598b, 0x0b406b, 0x092b4e}[layer]
		for x := 0; x < edge; x += 3 + rng.Intn(7) {
			y := 476 + layer*34 + int(26*math.Sin(float64(x)/88)) - x/9
			h := 14 + rng.Intn(33+layer*20)
			r := max(4, h/6)
			c.box(x, y, 13, 600-y, shade)
			for i := 0; i < 4; i++ {
				base := y + h*(i-3)/5
				w := r * (i + 2) / 5
				c.poly(shade, x, base-h*2/5, x+w, base+6, x, base+3, x-w, base+6)
			}
		}
	}
	for i := 0; i < 128; i++ {
		x, y := rng.Intn(edge), rng.Intn(518)
		if y < 150 && x > 24 && x < 330 {
			continue
		}
		c.circle(x, y, 1+rng.Intn(2), []int{white, 0xbfefff, 0x88daf3}[i%3])
	}
	c.box(edge, 0, width-edge, height, white)
	c.poly(0xff762b, 0, 0, 76, 0, 62, 7, 0, 7)
	c.poly(0xff762b, 86, 0, 99, 0, 85, 7, 72, 7)
	x := (edge - c.measure(43, product)) / 2
	before, after, _ := strings.Cut(product, "3")
	x = c.text(x, 97, 43, white, before)
	x = c.text(x, 97, 43, orange, "3")
	c.text(x, 97, 43, white, after)
	const caption = "PORTABLE SETUP"
	inset := (edge - c.measure(15, caption)) / 2
	c.box(42, 130, inset-56, 2, orange)
	c.box(edge-inset+14, 130, inset-56, 2, orange)
	c.text(inset, 136, 15, white, caption)
	c.box(0, 561, edge, 39, 0x092b4e)
	c.poly(0x60d8fd, 32, 577, 41, 563, 48, 573, 54, 566, 63, 577, 58, 577, 54, 572, 48, 579, 41, 569, 36, 577)
	platform := "LINUX"
	if runtime.GOOS == "windows" {
		platform = "WINDOWS"
	}
	c.text(73, 577, 13, 0xa4dff6, platform+"   /   x64")
}
