package main

import (
	"context"
	"errors"
	"image"
	"os/exec"
	"path/filepath"
	"time"
)

type page int

const (
	disc page = iota
	folder
	style
	installing
	complete
	setupUpdate
)

type action int

const (
	none action = iota
	browse
	upgrade
	checkSetup
	toggleSteam
	retrySteam
	classic
	remix
	back
	next
	cancel
	play
	finish
)

type button struct {
	id     action
	bounds image.Rectangle
}

type releaseResult struct {
	available availableSetup
	installed string
	err       error
}

type setup struct {
	current                 setupFile
	client                  releaseClient
	available               availableSetup
	fetch                   chan releaseResult
	bundle                  bundle
	choice                  choices
	page                    page
	focus, hover, pressed   action
	message                 string
	phase                   phase
	updates                 chan phase
	result                  chan error
	steamResult             chan error
	steamErr                error
	stop                    context.CancelFunc
	stopping, closing, done bool
}

func (s *setup) buttons() []button {
	left := button{back, image.Rect(400, 506, 520, 554)}
	right := button{next, image.Rect(714, 502, 912, 556)}
	switch s.page {
	case disc, folder:
		list := []button{{browse, image.Rect(400, 230, 912, 358)}}
		if s.page == disc {
			left.id = finish
			list = append(list, button{upgrade, image.Rect(400, 377, 912, 450)}, button{checkSetup, image.Rect(520, 506, 714, 554)})
		}
		if s.page == folder && requestSteam != nil {
			list = append(list, button{toggleSteam, image.Rect(400, 377, 912, 450)})
		}
		list = append(list, left)
		if (s.page == disc && s.choice.media != "") || (s.page == folder && s.choice.dest != "") {
			list = append(list, right)
		}
		return list
	case style:
		if !s.bundle.remix || s.choice.update {
			return []button{left, right}
		}
		return []button{
			{classic, image.Rect(400, 203, 912, 288)},
			{remix, image.Rect(400, 300, 912, 385)},
			left, right,
		}
	case setupUpdate:
		if s.fetch == nil {
			if s.available.tag != "" {
				return []button{left, right}
			}
			return []button{left}
		}
		fallthrough
	case installing:
		if s.stopping {
			return nil
		}
		right.id = cancel
		return []button{right}
	default:
		if s.steamResult != nil {
			return nil
		}
		left.id = finish
		right.id = play
		if s.steamErr != nil {
			return []button{left, {retrySteam, image.Rect(532, 506, 700, 554)}, right}
		}
		return []button{left, right}
	}
}

func (s *setup) hit(x, y int) action {
	for _, b := range s.buttons() {
		if image.Pt(x, y).In(b.bounds) {
			return b.id
		}
	}
	return none
}

func (s *setup) tab(delta int) {
	buttons := s.buttons()
	for i, b := range buttons {
		if b.id == s.focus {
			s.focus = buttons[(i+delta+len(buttons))%len(buttons)].id
			return
		}
	}
	if len(buttons) > 0 {
		s.focus = buttons[0].id
	}
}

func (s *setup) move(p page) {
	s.page = p
	s.message = ""
	s.hover = none
	s.pressed = none
	s.focus = next
	if (p == disc && s.choice.media == "") || (p == folder && s.choice.dest == "") {
		s.focus = browse
	}
	if p == installing {
		s.focus = none
	}
	if p == complete {
		s.focus = finish
	}
}

func (s *setup) chooseUpdate() {
	path, err := pick(true, "Choose your existing "+product+" game folder")
	if errors.Is(err, context.Canceled) {
		return
	}
	if err == nil {
		var root string
		root, err = existingFolder(path)
		if err == nil {
			s.choice = choices{dest: root, update: true}
			s.move(style)
			return
		}
	}
	s.focus = upgrade
	s.message = err.Error()
}

func (s *setup) choose() {
	label := "Choose your SSX 3 USA Xbox ISO"
	if s.page == folder {
		label = "Choose where to create the " + product + " folder"
	}
	path, err := pick(s.page == folder, label)
	if errors.Is(err, context.Canceled) {
		return
	}
	if err == nil {
		if s.page == disc {
			err = validateISO(path)
			if err == nil {
				s.choice.media = path
			}
		} else {
			dest := filepath.Join(path, product)
			err = s.bundle.destination(dest, s.choice.remix)
			if err == nil {
				s.choice.dest = dest
			}
		}
	}
	if err != nil {
		s.message = err.Error()
		s.focus = browse
		return
	}
	s.focus = next
	s.message = ""
}

func (s *setup) begin() {
	ctx, stop := context.WithCancel(context.Background())
	s.stop = stop
	s.updates = make(chan phase, len(phaseText))
	s.result = make(chan error, 1)
	s.stopping = false
	s.phase = unpackRuntime
	s.move(installing)
	go func(c choices) {
		s.result <- s.bundle.install(ctx, c, func(p phase) { s.updates <- p })
	}(s.choice)
}

func (s *setup) startShortcut() {
	ctx, cancel := context.WithCancel(context.Background())
	s.stop = cancel
	s.steamErr = nil
	s.steamResult = make(chan error, 1)
	s.focus, s.hover, s.pressed = none, none, none
	s.message = ""
	go func(result chan error, dest string) {
		result <- requestSteam(ctx, dest)
	}(s.steamResult, s.choice.dest)
}

func (s *setup) fetchSetup() {
	ctx, stop := context.WithCancel(context.Background())
	s.stop = stop
	s.stopping = false
	s.move(setupUpdate)
	s.focus = cancel
	s.fetch = make(chan releaseResult, 1)
	go func(ch chan releaseResult, client releaseClient, current setupFile, available availableSetup) {
		var result releaseResult
		if available.tag == "" {
			result.available, result.err = client.check(ctx)
		} else {
			result.installed, result.err = client.replace(ctx, current, available)
		}
		ch <- result
	}(s.fetch, s.client, s.current, s.available)
}

func (s *setup) update() bool {
	if s.fetch != nil {
		select {
		case result := <-s.fetch:
			cancelled := s.stopping
			s.stop()
			s.fetch = nil
			s.stopping = false
			if s.closing {
				s.done = true
			} else if result.err != nil || (cancelled && result.installed == "") {
				s.move(disc)
				s.focus = checkSetup
				if result.err != nil && !errors.Is(result.err, context.Canceled) {
					s.message = result.err.Error()
				}
			} else if result.installed != "" {
				s.done = true
				cmd := exec.Command(result.installed)
				cmd.Dir = filepath.Dir(result.installed)
				hideConsole(cmd)
				if err := cmd.Start(); err != nil {
					s.done = false
					s.available = availableSetup{}
					s.move(disc)
					s.message = "Updated Setup. Close this window and reopen the installer."
				} else {
					cmd.Process.Release()
				}
			} else {
				s.available = result.available
				s.focus = back
				if s.available.tag != "" {
					s.focus = next
				}
			}
			return true
		default:
			return false
		}
	}
	if s.steamResult != nil {
		select {
		case s.steamErr = <-s.steamResult:
			s.stop()
			s.steamResult = nil
			s.focus = finish
			return true
		default:
			return false
		}
	}
	if s.page != installing {
		return false
	}
	select {
	case p := <-s.updates:
		s.phase = p
	case err := <-s.result:
		s.stop()
		if s.closing {
			s.done = true
			return true
		}
		if err == nil {
			s.move(complete)
			if s.choice.steam && !s.stopping {
				s.startShortcut()
			} else {
				s.choice.steam = false
			}
			return true
		}
		s.move(style)
		if !errors.Is(err, context.Canceled) {
			s.message = err.Error()
		}
	default:
		return false
	}
	return true
}

func (s *setup) close() {
	if s.page != installing && s.fetch == nil {
		s.done = true
		return
	}
	s.closing = true
	s.activate(cancel)
}

func (s *setup) activate(a action) {
	switch a {
	case toggleSteam:
		if s.page == folder && requestSteam != nil {
			s.choice.steam = !s.choice.steam
			s.focus = toggleSteam
		}
	case retrySteam:
		if s.page == complete && s.steamErr != nil {
			s.startShortcut()
		}
	case checkSetup:
		if s.page == disc {
			s.available = availableSetup{}
			s.fetchSetup()
		}
	case upgrade:
		if s.page == disc {
			s.chooseUpdate()
		}
	case browse:
		s.choose()
	case classic, remix:
		if a == remix && !s.bundle.remix {
			return
		}
		s.choice.remix = a == remix
		s.focus = a
		s.message = ""
	case back:
		if s.fetch != nil {
			s.activate(cancel)
		} else if s.page == setupUpdate {
			s.move(disc)
			s.focus = checkSetup
		} else if s.page == style && s.choice.update {
			s.choice = choices{}
			s.move(disc)
			s.focus = upgrade
		} else if s.page == disc || s.page == complete {
			s.done = true
		} else if s.page == installing {
			s.activate(cancel)
		} else {
			s.move(s.page - 1)
		}
	case next:
		switch s.page {
		case setupUpdate:
			if s.fetch == nil && s.available.tag != "" {
				s.fetchSetup()
			}
		case disc:
			if err := validateISO(s.choice.media); err != nil {
				s.message = err.Error()
				return
			}
			s.move(folder)
		case folder:
			if err := s.bundle.destination(s.choice.dest, s.choice.remix); err != nil {
				s.message = err.Error()
				return
			}
			s.move(style)
		case style:
			if s.choice.update {
				s.begin()
				return
			}
			if err := s.bundle.destination(s.choice.dest, s.choice.remix); err != nil {
				s.move(folder)
				s.message = err.Error()
				return
			}
			s.begin()
		}
	case cancel:
		if s.page == installing || s.fetch != nil {
			s.stopping = true
			s.stop()
		}
	case finish:
		s.done = true
	case play:
		if s.page != complete {
			return
		}
		cmd := exec.Command(filepath.Join(s.choice.dest, product+suffix))
		cmd.Dir = s.choice.dest
		hideConsole(cmd)
		if err := cmd.Start(); err != nil {
			s.message = err.Error()
			return
		}
		cmd.Process.Release()
		s.done = true
	}
}

func (s *setup) key(key int32, shift bool) {
	switch key {
	case 27:
		s.activate(back)
	case 9, 1073741903, 1073741904, 1073741905, 1073741906:
		if shift || key == 1073741904 || key == 1073741906 {
			s.tab(-1)
		} else {
			s.tab(1)
		}
	case 13, 32, 1073741912:
		s.activate(s.focus)
	}
}

func wizard(b bundle, current setupFile) error {
	ui, err := openWindow(b)
	if err != nil {
		return err
	}
	defer ui.close()
	canvas, err := newCanvas(b)
	if err != nil {
		return err
	}
	defer canvas.close()
	s := setup{bundle: b, current: current}
	s.move(disc)
	defer func() {
		if s.fetch != nil {
			s.stop()
			<-s.fetch
		}
		if s.steamResult != nil {
			s.stop()
			<-s.steamResult
		}
		if s.page == installing && !s.done {
			s.stop()
			<-s.result
		}
	}()
	dirty := true
	last := time.Now()
	for !s.done {
		dirty = s.update() || dirty
		if dirty || ((s.page == installing || s.fetch != nil) && time.Since(last) >= 80*time.Millisecond) {
			canvas.paint(&s)
			if err = ui.draw(canvas.image); err != nil {
				return err
			}
			dirty = false
			last = time.Now()
		}
		if s.done {
			break
		}
		var e event
		if ui.wait(&e, 40) == 0 {
			continue
		}
		switch e.kind {
		case quit:
			s.close()
		case windowEvent:
			if e.data[8] == 14 {
				s.close()
			}
		case keyDown:
			if e.data[9] == 0 {
				s.key(e.word(16), e.data[20]&3 != 0)
			}
		case mouseMotion, mouseDown, mouseUp:
			target := s.hit(int(e.word(16)), int(e.word(20)))
			if e.kind == mouseMotion && target == s.hover {
				continue
			}
			s.hover = target
			if e.kind == mouseDown && e.data[12] == 1 {
				s.pressed = target
				s.focus = target
			}
			if e.kind == mouseUp && e.data[12] == 1 {
				pressed := s.pressed
				s.pressed = none
				if pressed != none && pressed == target {
					s.activate(target)
				}
			}
		default:
			continue
		}
		dirty = true
	}
	return nil
}
