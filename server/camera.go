package main

import (
	"bufio"
	"context"
	"errors"
	"io"
	"log"
	"os/exec"
	"sync"
	"sync/atomic"
	"time"

	"github.com/pion/webrtc/v4/pkg/media/h264reader"
)

// Camera runs an H.264 source only while someone is watching and hands each
// encoded frame to onFrame (which writes it to the shared WebRTC track).
type Camera struct {
	cmd     []string
	onFrame func(frame []byte, duration time.Duration)

	mu       sync.Mutex
	users    int
	cancel   context.CancelFunc
	stopping *time.Timer

	frames atomic.Int64 // frames since the last FPS sample
	fps    atomic.Int64
}

// NewCamera runs cmd (which must write an H.264 Annex-B stream to stdout) on demand.
func NewCamera(cmd []string, onFrame func([]byte, time.Duration)) *Camera {
	c := &Camera{cmd: cmd, onFrame: onFrame}
	go func() {
		for range time.Tick(time.Second) {
			c.fps.Store(c.frames.Swap(0))
		}
	}()
	return c
}

func (c *Camera) FPS() int   { return int(c.fps.Load()) }
func (c *Camera) Live() bool { return c.fps.Load() > 0 }
func (c *Camera) Viewers() int {
	c.mu.Lock()
	defer c.mu.Unlock()
	return c.users
}

// Acquire starts the camera if needed. Call release when the viewer leaves; the camera
// stops 10 s after the last one, so a quick page reload doesn't restart it.
func (c *Camera) Acquire() (release func()) {
	c.mu.Lock()
	defer c.mu.Unlock()
	c.users++
	if c.stopping != nil {
		c.stopping.Stop()
		c.stopping = nil
	}
	if c.cancel == nil {
		ctx, cancel := context.WithCancel(context.Background())
		c.cancel = cancel
		go c.run(ctx)
	}
	var once sync.Once
	return func() { once.Do(c.release) }
}

func (c *Camera) release() {
	c.mu.Lock()
	defer c.mu.Unlock()
	c.users--
	if c.users > 0 || c.cancel == nil {
		return
	}
	c.stopping = time.AfterFunc(10*time.Second, func() {
		c.mu.Lock()
		defer c.mu.Unlock()
		if c.users == 0 && c.cancel != nil {
			c.cancel()
			c.cancel = nil
		}
	})
}

func (c *Camera) run(ctx context.Context) {
	for ctx.Err() == nil {
		if err := c.stream(ctx); err != nil && ctx.Err() == nil {
			log.Printf("camera: %v; retrying in 2 s", err)
		}
		select {
		case <-ctx.Done():
		case <-time.After(2 * time.Second):
		}
	}
}

// stream runs the encoder and groups its NAL units into one sample per frame.
func (c *Camera) stream(ctx context.Context) error {
	cmd := exec.CommandContext(ctx, c.cmd[0], c.cmd[1:]...)
	out, err := cmd.StdoutPipe()
	if err != nil {
		return err
	}
	if err := cmd.Start(); err != nil {
		return err
	}
	log.Printf("camera: started %s", c.cmd[0])
	defer cmd.Wait()

	reader, err := h264reader.NewReader(bufio.NewReaderSize(out, 256*1024))
	if err != nil {
		return err
	}
	var frame []byte
	last := time.Now()
	for {
		nal, err := reader.NextNAL()
		if err != nil {
			if errors.Is(err, io.EOF) {
				return errors.New("encoder exited")
			}
			return err
		}
		frame = append(frame, 0, 0, 0, 1)
		frame = append(frame, nal.Data...)
		// SPS/PPS/SEI ride along with the picture that follows them. The encoders we use
		// put one slice in each frame, so a slice ends the frame.
		if nal.UnitType == h264reader.NalUnitTypeCodedSliceIdr || nal.UnitType == h264reader.NalUnitTypeCodedSliceNonIdr {
			now := time.Now()
			c.onFrame(frame, now.Sub(last))
			c.frames.Add(1)
			last = now
			frame = nil
		}
	}
}
