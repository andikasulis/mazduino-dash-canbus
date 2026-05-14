# Mazduino DASH CANBus
Mazduino DASH CANBus is an ESP32-based project that enables communication using the CAN (Controller Area Network) protocol. This project is designed to read and display data from a vehicle's ECU using a CANBUS module.

### Key Features:
- Communication with ECU using the CAN protocol.
- Support for real-time data display.
- Easy integration with other hardware.

## Build and Upload

This project uses PlatformIO.

### 2.4 inch TFT, 320x240 ILI9341

The default `esp32dev` environment is configured for a 2.4 inch 320x240 display:

```bash
pio run -e esp32dev -t upload
```

Current display settings for this environment are defined in `platformio.ini`:

```ini
-D ILI9341_DRIVER
-D DISPLAY_WIDTH=320
-D DISPLAY_HEIGHT=240
-D DISPLAY_ROTATION=3
-D DISABLE_SPLASH=1
```

The splash screen is disabled for 2.4 inch builds because the bundled splash images are 480x320 and will be cropped on a 320x240 panel.

### 3.5 inch TFT, 480x320 ILI9488

Use the 3.5 inch environment when building for a 480x320 ILI9488 display:

```bash
pio run -e esp32dev-kmrtm35018 -t upload
```

That environment uses:

```ini
-D ILI9488_DRIVER
```

The dashboard layout automatically uses the larger font set on 480x320 builds. The smaller proportional font adjustments only apply when `DISPLAY_WIDTH <= 320`.

### Serial Port

On macOS with a CP2102 USB-UART adapter, prefer:

```ini
upload_port = /dev/cu.usbserial-0001
monitor_port = /dev/cu.usbserial-0001
upload_speed = 115200
```

Check available ports with:

```bash
pio device list
```

### Photo
Showcasing the hardware used.

![Image Description](assets/mazduino-display-esp32-canbus-1.jpeg)
### Video
Demonstrating the device in real-world applications.

<video width="640" height="360" controls>
  <source src="assets/canbus-display.mp4" type="video/mp4">
  Your browser does not support the video tag.
</video>

## How to Buy a PCB?
- [Buy on Tokopedia](https://tk.tokopedia.com/ZSkFr6LX6/)
- [Visit Mazduino](https://www.mazduino.com)

## References:
- [Haltech CAN ECU Broadcast Protocol](https://support.haltech.com/portal/en/kb/articles/haltech-can-ecu-broadcast-protocol)
- https://rop.nl/truetype2gfx/
- **[Image2CPP Tool](https://github.com/amrikarisma/image2cpp)** - Online tool for converting images to C/C++ arrays for embedded displays
