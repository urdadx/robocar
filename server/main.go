// RoboCar Pi server: serves the controller page, streams the Pi camera, and relays
// joystick commands to the ESP32.
//
//	GET  /          controller page
//	POST /webrtc    WebRTC offer (SDP) in, answer out: live H.264 camera video (also for the car's page)
//	GET  /ws        WebSocket. Browser to Pi: "drive <throttle> <steer>", "stop", "look <position>", "ping <n>".
//	                Pi to browser, JSON: {"type":"status",...} when anything changes,
//	                {"type":"pong","n":<n>} in reply to a ping.
package main

import (
	"context"
	"embed"
	"encoding/json"
	"flag"
	"fmt"
	"io/fs"
	"log"
	"net/http"
	"os"
	"strconv"
	"strings"
	"time"

	"github.com/coder/websocket"
)

//go:embed web
var webFS embed.FS

func main() {
	addr := flag.String("addr", ":8080", "listen address")
	carHost := flag.String("car", "robocar.local", "the ESP32's host name or IP")
	camMode := flag.String("camera", "rpicam", "rpicam, or fake (a test pattern from ffmpeg)")
	width := flag.Int("width", 1024, "video width")
	height := flag.Int("height", 768, "video height")
	fps := flag.Int("fps", 30, "video frame rate")
	bitrate := flag.Int("bitrate", 4_000_000, "video bitrate, bits per second")
	flag.Parse()

	w, h, f, b := strconv.Itoa(*width), strconv.Itoa(*height), strconv.Itoa(*fps), strconv.Itoa(*bitrate)
	var cmd []string
	switch *camMode {
	case "rpicam":
		// Baseline profile (no B-frames) plays in every browser and adds no reordering delay.
		// A keyframe every second lets a new viewer start quickly. The 1296x972 sensor mode
		// uses the whole sensor (full field of view, 2x2 binned so brighter) at up to 46 fps;
		// smaller modes crop the middle.
		cmd = []string{"rpicam-vid", "-n", "-t", "0", "--codec", "h264", "--profile", "baseline",
			"--inline", "--intra", f, "--flush", "--mode", "1296:972", "--width", w, "--height", h,
			"--framerate", f, "-b", b, "-o", "-"}
	case "fake":
		cmd = []string{"ffmpeg", "-hide_banner", "-loglevel", "error", "-re",
			"-f", "lavfi", "-i", "testsrc2=size=" + w + "x" + h + ":rate=" + f,
			"-c:v", "libx264", "-preset", "ultrafast", "-tune", "zerolatency", "-profile:v", "baseline",
			"-x264-params", "keyint=" + f + ":sliced-threads=0", "-b:v", b, "-f", "h264", "-"}
	default:
		log.Fatalf("unknown -camera %q", *camMode)
	}
	video := NewVideo()
	cam := NewCamera(cmd, video.WriteFrame)
	video.cam = cam

	car := NewCar(*carHost)
	go car.Run(context.Background())

	web, _ := fs.Sub(webFS, "web")
	mux := http.NewServeMux()
	mux.Handle("GET /", withCaching(http.FileServerFS(web)))
	mux.HandleFunc("GET /ws", socketHandler(car, cam))
	mux.HandleFunc("POST /webrtc", allowOrigin("http://"+*carHost, video.offerHandler))

	log.Printf("RoboCar server on %s, car at %s, camera %s", *addr, *carHost, *camMode)
	log.Fatal(http.ListenAndServe(*addr, mux))
}

// Status is what the page shows about the car, camera and Pi.
type Status struct {
	Type string `json:"type"` // always "status"
	Car  struct {
		Online bool   `json:"online"`
		RTT    int    `json:"rtt"`
		Host   string `json:"host"`
		Look   int    `json:"look"`
	} `json:"car"`
	Cam struct {
		Online bool `json:"online"`
		FPS    int  `json:"fps"`
	} `json:"cam"`
	Pi struct {
		Temp float64 `json:"temp"`
	} `json:"pi"`
}

func currentStatus(car *Car, cam *Camera) Status {
	s := Status{Type: "status"}
	s.Car.Online, s.Car.RTT, s.Car.Host, s.Car.Look = car.Online(), car.RTT(), car.Host(), car.Look()
	s.Cam.Online, s.Cam.FPS = cam.Live(), cam.FPS()
	s.Pi.Temp = cpuTemp()
	return s
}

// socketHandler is the page's one connection to the Pi. It forwards joystick commands to
// the car, answers pings, and pushes status whenever it changes. The car is told to stop
// when the page goes away.
func socketHandler(car *Car, cam *Camera) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		conn, err := websocket.Accept(w, r, nil)
		if err != nil {
			return
		}
		ctx, cancel := context.WithCancel(r.Context())
		defer func() {
			cancel()
			car.Send("stop")
			conn.CloseNow()
		}()
		// coder/websocket allows writes from several goroutines at once.
		write := func(v any) error {
			b, _ := json.Marshal(v)
			wctx, done := context.WithTimeout(ctx, 2*time.Second)
			defer done()
			return conn.Write(wctx, websocket.MessageText, b)
		}

		go func() {
			var last Status
			t := time.NewTicker(250 * time.Millisecond)
			defer t.Stop()
			for first := true; ; first = false {
				if s := currentStatus(car, cam); first || s != last {
					if write(s) != nil {
						cancel()
						return
					}
					last = s
				}
				select {
				case <-ctx.Done():
					return
				case <-t.C:
				}
			}
		}()

		for {
			_, data, err := conn.Read(ctx)
			if err != nil {
				return
			}
			msg := string(data)
			var t, s, n int64
			switch {
			case strings.HasPrefix(msg, "drive "):
				if _, err := fmt.Sscanf(msg, "drive %d %d", &t, &s); err == nil {
					car.Send(fmt.Sprintf("drive %d %d", clamp(t), clamp(s)))
				}
			case strings.HasPrefix(msg, "look "):
				if _, err := fmt.Sscanf(msg, "look %d", &t); err == nil {
					car.Turn(clamp(t))
				}
			case msg == "stop":
				car.Send("stop")
			case strings.HasPrefix(msg, "ping "):
				if _, err := fmt.Sscanf(msg, "ping %d", &n); err == nil {
					write(map[string]any{"type": "pong", "n": n})
				}
			}
		}
	}
}

func clamp(v int64) int64 { return max(-100, min(100, v)) }

// cpuTemp reads the SoC temperature in °C, or 0 where there is no sensor.
func cpuTemp() float64 {
	b, err := os.ReadFile("/sys/class/thermal/thermal_zone0/temp")
	if err != nil {
		return 0
	}
	milli, err := strconv.Atoi(strings.TrimSpace(string(b)))
	if err != nil {
		return 0
	}
	return float64(milli/100) / 10
}

// withCaching lets phones keep the fonts for a year (they never change under the same name),
// while the page itself is always checked so a new deploy shows up on the next load.
func withCaching(next http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if strings.HasPrefix(r.URL.Path, "/fonts/") {
			w.Header().Set("Cache-Control", "public, max-age=31536000, immutable")
		} else {
			w.Header().Set("Cache-Control", "no-cache")
		}
		next.ServeHTTP(w, r)
	})
}

// allowOrigin lets pages from one other site read h's responses: the ESP32's backup page,
// so it can show the camera too. Pages from any other site still can't.
func allowOrigin(origin string, h http.HandlerFunc) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		w.Header().Add("Vary", "Origin")
		if r.Header.Get("Origin") == origin {
			w.Header().Set("Access-Control-Allow-Origin", origin)
		}
		h(w, r)
	}
}
