package main

import (
	"context"
	"fmt"
	"log"
	"os/exec"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"github.com/coder/websocket"
)

// Car keeps a WebSocket open to the ESP32 and forwards driving commands to it.
// The ESP32 stops on its own if commands stop arriving for 400 ms, so a lost
// phone or a dead Pi can't leave the car running.
type Car struct {
	host string

	mu     sync.Mutex
	conn   *websocket.Conn
	online atomic.Bool
	rttMs  atomic.Int64
	look   atomic.Int64 // where the camera points, -100..100
}

func NewCar(host string) *Car { return &Car{host: host} }

func (c *Car) Host() string { return c.host }
func (c *Car) Online() bool { return c.online.Load() }
func (c *Car) RTT() int     { return int(c.rttMs.Load()) }
func (c *Car) Look() int    { return int(c.look.Load()) }

// Run connects to the car and reconnects whenever the link drops.
func (c *Car) Run(ctx context.Context) {
	start := time.Now()
	for ctx.Err() == nil {
		if err := c.session(ctx, start); err != nil && ctx.Err() == nil {
			log.Printf("car: %v; retrying in 2 s", err)
		}
		select {
		case <-ctx.Done():
		case <-time.After(2 * time.Second):
		}
	}
}

func (c *Car) session(ctx context.Context, start time.Time) error {
	addr := resolve(c.host)
	dialCtx, cancel := context.WithTimeout(ctx, 4*time.Second)
	conn, _, err := websocket.Dial(dialCtx, "ws://"+addr+"/ws", nil)
	cancel()
	if err != nil {
		return fmt.Errorf("can't reach %s: %w", c.host, err)
	}
	log.Printf("car: connected to %s (%s)", c.host, addr)

	c.mu.Lock()
	c.conn = conn
	c.mu.Unlock()
	c.online.Store(true)
	defer func() {
		c.mu.Lock()
		c.conn = nil
		c.mu.Unlock()
		c.online.Store(false)
		conn.CloseNow()
	}()

	sessCtx, stop := context.WithCancel(ctx)
	defer stop()
	go func() {
		t := time.NewTicker(time.Second)
		defer t.Stop()
		for {
			select {
			case <-sessCtx.Done():
				return
			case <-t.C:
				c.Send(fmt.Sprintf("ping %d", time.Since(start).Milliseconds()))
			}
		}
	}()

	for {
		readCtx, cancel := context.WithTimeout(sessCtx, 5*time.Second) // pongs arrive every second
		_, data, err := conn.Read(readCtx)
		cancel()
		if err != nil {
			return fmt.Errorf("link lost: %w", err)
		}
		var n int64
		if _, err := fmt.Sscanf(string(data), "pong %d", &n); err == nil {
			c.rttMs.Store(time.Since(start).Milliseconds() - n)
		} else if _, err := fmt.Sscanf(string(data), "look %d", &n); err == nil {
			c.look.Store(n)
		}
	}
}

// Turn points the camera and remembers where, so a page that loads later knows.
func (c *Car) Turn(position int64) {
	c.look.Store(position)
	c.Send(fmt.Sprintf("look %d", position))
}

// Send writes one command to the car. It drops the command if the car is offline.
func (c *Car) Send(cmd string) {
	c.mu.Lock()
	conn := c.conn
	c.mu.Unlock()
	if conn == nil {
		return
	}
	ctx, cancel := context.WithTimeout(context.Background(), 300*time.Millisecond)
	defer cancel()
	conn.Write(ctx, websocket.MessageText, []byte(cmd))
}

// resolve turns a .local name into an IP using the system resolver (avahi on the Pi),
// which Go's own resolver can't do in a static build.
func resolve(host string) string {
	if !strings.HasSuffix(host, ".local") {
		return host
	}
	out, err := exec.Command("getent", "ahostsv4", host).Output()
	if err != nil {
		return host
	}
	if f := strings.Fields(string(out)); len(f) > 0 {
		return f[0]
	}
	return host
}
