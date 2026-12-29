SKETCH := firmware/robocar
FQBN   := esp32:esp32:esp32
PORT   ?= $(firstword $(wildcard /dev/ttyUSB* /dev/ttyACM*))
CLI    ?= arduino-cli

PI     ?= wahabspi

.PHONY: build flash monitor secrets pi dev

# The title font, built into the firmware from the same git-ignored file the Pi serves.
FONT := server/web/fonts/Roguepunk.ttf

build: $(SKETCH)/controls.h $(if $(wildcard $(FONT)),$(SKETCH)/font.h)
	$(CLI) compile --fqbn $(FQBN) --build-path build $(SKETCH)

flash: build
	@test -n "$(PORT)" || (echo "No ESP32 found. Plug it in over USB, or pass PORT=/dev/ttyUSB0" && exit 1)
	$(CLI) upload --fqbn $(FQBN) --input-dir build -p $(PORT) $(SKETCH)

monitor:
	@test -n "$(PORT)" || (echo "No ESP32 found. Plug it in over USB, or pass PORT=/dev/ttyUSB0" && exit 1)
	$(CLI) monitor -p $(PORT) -c baudrate=115200

secrets: $(SKETCH)/secrets.h

$(SKETCH)/secrets.h:
	cp $(SKETCH)/secrets.example.h $@
	@echo "Created $@. Put your Wi-Fi name and password in it."

$(SKETCH)/font.h: $(FONT)
	@echo "// Generated from $(FONT) by make. Not in git: the font is for personal use only." > $@
	@echo "#pragma once" >> $@
	@echo "#include <stdint.h>" >> $@
	@echo "#include <stddef.h>" >> $@
	xxd -i -n TITLE_FONT $< | sed 's/^unsigned char/const uint8_t/; s/^unsigned int/const size_t/' >> $@

# The page controls, shared by the Pi's page and the ESP32's.
$(SKETCH)/controls.h: server/web/controls.js
	@{ echo "// Generated from $< by make."; echo "#pragma once"; \
	  echo 'const char CONTROLS_JS[] = R"controls('; cat $<; echo ')controls";'; } > $@

# Build the Pi server and install it on the Pi; it starts now and on every boot.
pi:
	cd server && GOOS=linux GOARCH=arm64 CGO_ENABLED=0 go build -trimpath -ldflags="-s -w" -o ../build/robocar-server .
	scp build/robocar-server server/robocar.service $(PI):/tmp/
	ssh $(PI) 'sudo install -D -m 755 /tmp/robocar-server /opt/robocar/robocar-server && \
	  sed "s/^User=.*/User=$$(whoami)/" /tmp/robocar.service | sudo tee /etc/systemd/system/robocar.service >/dev/null && \
	  sudo systemctl daemon-reload && sudo systemctl enable robocar && sudo systemctl restart robocar'
	@echo "Open http://$(PI) (or http://pi.local on the same Wi-Fi)"

# Run the server on this computer with a test-pattern camera.
dev:
	cd server && go run . -camera fake
