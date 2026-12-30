package main

import (
	"fmt"
	"image"
	"image/draw"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

func (c *canvas) fit(size int, s string, limit int) string {
	if c.measure(size, s) <= limit {
		return s
	}
	r := []rune(s)
	n := min(len(r), limit/4)
	for n > 0 {
		shortened := string(r[:n/3]) + "…" + string(r[len(r)-(n-n/3):])
		if c.measure(size, shortened) <= limit {
			return shortened
		}
		n--
	}
	return "…"
}

func (c *canvas) check(x, y, rgb int) {
	c.poly(rgb, x-8, y, x-6, y-2, x-2, y+2, x+6, y-6, x+8, y-4, x-2, y+6)
}

func (c *canvas) steps(p page, hasRemix, update bool) {
	last := "Review"
	if hasRemix {
		last = "Artwork"
	}
	labels := []string{"Setup", "Location", last}
	if update {
		labels = []string{"Update", "Location", "Review"}
	}
	for i, label := range labels {
		x := 400 + 182*i
		fg, bg := muted, 0xe9eff4
		if page(i) == p {
			fg, bg = navy, orange
		} else if page(i) < p {
			fg, bg = blue, blue
		}
		c.circle(x+15, 62, 15, bg)
		if page(i) < p {
			c.check(x+15, 62, white)
		} else {
			c.text(x+11, 67, 15, navy, fmt.Sprint(i+1))
		}
		c.text(x+41, 68, 15, fg, label)
		if i != 2 {
			c.box(x+134, 61, 34, 2, 0xd8e4ed)
		}
	}
}

func (c *canvas) picker(s *setup, active bool) {
	path, label, detail := s.choice.media, "Select Xbox ISO", "Choose an .iso or .xiso file"
	if s.page == folder {
		path, label, detail = s.choice.dest, "Select folder", "A new "+product+" folder will be created"
	}
	border, fill := 0xc1d4e0, 0xf6fafd
	if active {
		border, fill = blue, ice
	}
	c.round(400, 230, 512, 128, 14, border)
	c.round(402, 232, 508, 124, 12, fill)
	c.circle(451, 294, 30, white)
	if s.page == disc {
		c.circle(451, 294, 20, blue)
		c.circle(451, 294, 17, ice)
		c.circle(451, 294, 7, blue)
		c.circle(451, 294, 4, white)
		c.poly(blue, 438, 284, 440, 282, 445, 287, 443, 289)
		c.poly(blue, 459, 299, 464, 304, 462, 306, 457, 301)
	} else {
		c.round(431, 279, 18, 14, 4, blue)
		c.round(431, 283, 39, 26, 4, blue)
		c.poly(ice, 434, 290, 467, 290, 463, 306, 434, 306)
	}
	if path != "" {
		if s.page == folder {
			label = product + " folder"
		} else {
			label = filepath.Base(path)
		}
		detail = path
	}
	size := 18
	if s.page == disc && path != "" {
		size = 17
	}
	c.text(499, 289, size, navy, c.fit(size, label, 262))
	c.text(499, 314, 14, muted, c.fit(14, detail, 264))
	c.round(778, 274, 111, 40, 9, blue)
	caption := "Browse"
	if path != "" {
		caption = "Change"
	}
	c.text(833-c.measure(15, caption)/2, 299, 15, white, caption)
}

func (c *canvas) option(s *setup, b button, active bool) {
	y := b.bounds.Min.Y
	heading, body := "Classic", "Original menus, fonts and skies"
	if b.id == remix {
		heading = "Remix"
		extra := float64(s.bundle.requiredBytes(true)-s.bundle.requiredBytes(false)) / (1 << 20)
		body = fmt.Sprintf("Enhanced menus, fonts and skies  ·  +%.1f MiB", extra)
	}
	selected := (b.id == remix) == s.choice.remix
	border, fill := 0xd3dfea, white
	if selected {
		border, fill = blue, ice
	}
	if active {
		border = orange
	}
	c.round(400, y, 512, 85, 12, border)
	c.round(402, y+2, 508, 81, 10, fill)
	c.circle(432, y+42, 11, muted)
	c.circle(432, y+42, 9, white)
	if selected {
		c.circle(432, y+42, 7, blue)
	}
	c.text(459, y+37, 18, navy, heading)
	c.text(459, y+61, 16, muted, body)
}

func (c *canvas) button(s *setup, b button, active bool) {
	r := b.bounds
	if b.id == upgrade {
		border, fill := 0xc1d4e0, white
		if active {
			border, fill = blue, ice
		}
		c.round(400, 377, 512, 73, 12, border)
		c.round(402, 379, 508, 69, 10, fill)
		c.circle(433, 414, 18, blue)
		c.poly(white, 425, 412, 431, 412, 431, 404, 435, 404, 435, 412, 441, 412, 433, 420)
		c.box(425, 422, 16, 2, white)
		c.text(466, 408, 18, navy, "Update existing game")
		c.text(466, 431, 15, muted, "Choose the game folder. No ISO needed.")
		return
	}
	if b.id == toggleSteam {
		border, fill := 0xc1d4e0, white
		if active || s.choice.steam {
			border, fill = blue, ice
		}
		c.round(r.Min.X, r.Min.Y, r.Dx(), r.Dy(), 12, border)
		c.round(r.Min.X+2, r.Min.Y+2, r.Dx()-4, r.Dy()-4, 10, fill)
		c.round(420, 401, 25, 25, 5, blue)
		if s.choice.steam {
			c.check(433, 414, white)
		} else {
			c.round(422, 403, 21, 21, 3, white)
		}
		c.text(462, 408, 18, navy, "Add to Steam")
		c.text(462, 431, 15, muted, "Keep Steam open to add a non-Steam shortcut.")
		return
	}
	if b.id == browse {
		c.picker(s, active)
		return
	}
	if b.id == classic || b.id == remix {
		c.option(s, b, active)
		return
	}
	label := "Continue"
	if s.page == style {
		label = "Install"
		if s.choice.update {
			label = "Update"
		}
	}
	primary := b.id == next || b.id == play
	switch b.id {
	case back:
		label = "Back"
	case finish:
		label = "Close"
	case play:
		label = "Play"
	case cancel:
		label = "Cancel"
	case checkSetup:
		label = "Check for updates"
	case next:
		if s.page == setupUpdate {
			label = "Update Setup"
			if runtime.GOOS == "windows" {
				label = "Open MSI"
			}
		}
	case retrySteam:
		label = "Retry Steam"
	}
	x, y := r.Min.X, r.Min.Y
	if primary {
		bg := orange
		if active {
			bg = 0xff964f
		}
		if s.pressed == b.id {
			bg = 0xff6519
		}
		c.round(x, y, r.Dx(), r.Dy(), 11, bg)
		c.text(x+85-c.measure(18, label)/2, y+34, 18, navy, label)
		c.poly(navy, x+151, y+26, x+162, y+26, x+157, y+21, x+159, y+19, x+168, y+28, x+159, y+37, x+157, y+35, x+162, y+30, x+151, y+30)
	} else {
		if active {
			c.round(x, y, r.Dx(), r.Dy(), 10, ice)
		}
		c.text(x+(r.Dx()-c.measure(18, label))/2, y+r.Dy()/2+6, 18, blue, label)
	}
	if s.focus == b.id && s.hover == none {
		c.box(x+14, r.Max.Y+4, r.Dx()-28, 2, blue)
	}
}

func (c *canvas) paint(s *setup) {
	draw.Draw(c.image, c.image.Bounds(), c.landscape, image.Point{}, draw.Src)
	if s.page == setupUpdate {
		c.text(400, 68, 16, blue, "GITHUB    /    "+repository)
	} else {
		c.steps(s.page, s.bundle.remix, s.choice.update)
	}
	headline := []string{"Install or update", "Where to install?", "Choose your look", "Installing " + product, "Ready to ride", "Installer updates"}[s.page]
	if s.page == style && !s.bundle.remix {
		headline = "Review setup"
	}
	if s.choice.update {
		if s.page == style {
			headline = "Review update"
		}
		if s.page == installing {
			headline = "Updating " + product
		}
	}
	c.text(400, 151, 37, navy, headline)
	space := fmt.Sprintf("%.2f GiB", float64(s.bundle.requiredBytes(s.choice.remix))/(1<<30))
	switch s.page {
	case disc:
		c.text(400, 187, 17, muted, "For a new game, select your USA retail Xbox ISO.")
		c.text(400, 213, 15, blue, "Setup v"+release+"    /    "+repository)
	case setupUpdate:
		c.text(400, 187, 17, muted, "Stable Classic releases for this platform")
		c.round(400, 218, 512, 145, 12, ice)
		c.text(422, 250, 15, blue, "Current installer")
		c.text(422, 277, 18, navy, "v"+release)
		c.box(422, 295, 468, 1, 0xc1d4e0)
		status := "No newer version available"
		if s.available.tag != "" {
			status = fmt.Sprintf("Available    %s    /    %.1f MiB", s.available.tag, float64(s.available.asset.Size)/(1<<20))
		}
		if s.fetch != nil {
			status = "Checking GitHub for updates…"
			if s.available.tag != "" {
				status = "Downloading and verifying " + s.available.tag + "…"
			}
			if s.stopping {
				status = "Cancelling…"
			}
			c.progress()
		}
		c.text(422, 334, 18, navy, status)
		if s.fetch == nil {
			if s.available.tag == "" {
				c.text(400, 407, 16, muted, "Go back to install or update your game.")
			} else {
				note := "Setup will replace this installer and reopen."
				if s.bundle.remix {
					note = "Classic opens separately. Your Remix installer stays."
				}
				detail := "To update your game, choose Update existing game."
				if runtime.GOOS == "windows" {
					note = "Download and open the verified Windows MSI."
					detail = "Use Update portable copy in Start for portable installs."
				}
				c.text(400, 400, 16, navy, note)
				c.text(400, 428, 16, muted, detail)
			}
		}
	case folder:
		c.text(400, 187, 17, muted, "Pick a writable location with at least "+space+" free.")
		if requestSteam == nil {
			c.text(400, 400, 15, navy, "Portable by design")
			c.text(400, 426, 16, muted, "Move the whole folder to keep your settings and saves together.")
		}
	case style:
		if s.choice.update {
			c.text(400, 187, 17, muted, "Close the game before updating to v"+release+".")
			c.round(400, 216, 512, 170, 12, ice)
			c.text(422, 247, 15, blue, "Game folder")
			c.text(422, 274, 17, navy, c.fit(17, s.choice.dest, 466))
			c.box(422, 297, 468, 1, 0xc1d4e0)
			c.text(422, 330, 16, navy, "Keep saves, Replays, settings and artwork.")
			c.text(422, 357, 16, navy, "Your game data and shortcuts stay in place.")
			c.text(400, 427, 16, muted, fmt.Sprintf("%d MiB of free space needed.", (s.bundle.updateBytes()+(1<<20)-1)>>20))
			break
		}
		if !s.bundle.remix {
			c.text(400, 187, 17, muted, "Classic uses the original menus, fonts and skies.")
			c.round(400, 218, 512, 175, 12, ice)
			c.text(422, 251, 15, blue, "Disc image")
			c.text(422, 278, 17, navy, c.fit(17, filepath.Base(s.choice.media), 466))
			c.box(422, 304, 468, 1, 0xc1d4e0)
			c.text(422, 335, 15, blue, "Install folder")
			c.text(422, 362, 17, navy, c.fit(17, s.choice.dest, 466))
			detail := "Your ISO stays unchanged."
			if s.choice.steam {
				detail = "Add to Steam after installation."
			}
			c.text(400, 431, 16, muted, space+" required. "+detail)
			break
		}
		c.text(400, 183, 17, muted, "Choose which artwork to install with the game.")
		c.text(400, 418, 14, muted, c.fit(14, s.choice.dest, 508))
		c.text(400, 439, 14, muted, c.fit(14, filepath.Base(s.choice.media)+"   ·   "+space+" required", 508))
	case installing:
		label := "Keep the ISO available until setup finishes."
		labels := phaseText
		if s.choice.update {
			labels = updateText
			label = "Keep the game closed until the update finishes."
		}
		if s.stopping {
			label = "Cancelling and removing temporary files…"
		}
		c.text(400, 187, 17, muted, label)
		for i, line := range labels {
			y := 246 + i*53
			shade := muted
			if phase(i) < s.phase {
				c.circle(415, y, 12, blue)
				c.check(415, y, white)
			}
			if phase(i) > s.phase {
				c.circle(415, y, 12, 0xe0ebf1)
			}
			if phase(i) == s.phase {
				c.circle(415, y, 12, orange)
				c.circle(415, y, 5, white)
				shade = navy
			}
			c.text(445, y+6, 18, shade, line)
		}
		c.progress()
	case complete:
		message := "Your portable installation is complete."
		if s.choice.update {
			message = "Your portable game was updated to v" + release + "."
		}
		c.text(400, 187, 17, muted, message)
		c.round(400, 225, 512, 122, 12, ice)
		c.circle(438, 271, 17, blue)
		c.check(438, 271, white)
		name := "Classic"
		if s.choice.remix {
			name = "Remix"
		}
		if s.choice.update {
			name = "v" + release
		}
		c.text(470, 277, 21, navy, product+"   /   "+name)
		c.text(422, 316, 16, muted, c.fit(16, filepath.Join(s.choice.dest, product+suffix), 466))
		switch {
		case s.choice.update:
			c.text(400, 397, 16, navy, "Your saves, settings and artwork are unchanged.")
			c.text(400, 423, 16, muted, "Use your usual shortcut or choose Play.")
		case s.steamResult != nil:
			c.text(400, 397, 16, navy, "Sending shortcut request to Steam…")
		case s.steamErr != nil:
			c.text(400, 397, 16, navy, "Game installed. Steam shortcut unconfirmed.")
			c.text(400, 423, 16, muted, c.fit(16, s.steamErr.Error(), 510))
		case s.choice.steam:
			c.text(400, 397, 16, navy, "Shortcut request sent to Steam.")
			c.text(400, 423, 16, muted, "Look for "+product+" in your Steam library.")
		default:
			c.text(400, 397, 16, navy, "You can put the ISO away now.")
			c.text(400, 423, 16, muted, "Keep the whole "+product+" folder together when moving it.")
		}
	}
	if s.message != "" {
		msg, _, _ := strings.Cut(s.message, "\n")
		c.text(400, 466, 16, 0xb3321e, c.fit(16, msg, 510))
	}
	c.box(400, 480, 512, 1, 0xd8e4ed)
	for _, b := range s.buttons() {
		active := s.hover == b.id || (s.hover == none && s.focus == b.id)
		c.button(s, b, active)
	}
}

func (c *canvas) progress() {
	c.round(400, 405, 512, 8, 4, ice)
	pos := int(time.Now().UnixMilli() / 4 % 800)
	if pos > 400 {
		pos = 800 - pos
	}
	c.round(400+pos, 405, 112, 8, 4, orange)
}
