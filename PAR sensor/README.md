I have a greenhouse where I wanted to control the growlights by my Home Assistant.

I could have used a luminosity sensor, but I happened to have an Apogee SQ420 PAR (Photosynthetic Active Radiation) sensor, so why not use that.
https://www.apogeeinstruments.com/apogee-usb-sensors-and-linux/

Obstacle 1: It was supposed to be used from a Windows laptop with its client software.

Solution 1: https://www.apogeeinstruments.com/apogee-usb-sensors-and-linux/ documents how the sensor can be read from Python.


Obstacle 2: It is ancient python, an upgrade is in order.

Solution 2: See quantum_sensor.py. It is now tested to work.


Idea: Get an ESP32 board with 2 USB connections (one for power, the other for the sensor) and use that with the logic from the python file.

I got an ESP32 DevC-1-N16R8 S3 Development Board (https://www.amazon.de/-/en/WROOM-1-N16R8-ESP32-S3-DevKitC-1-Development-Bluetooth-Compatible/dp/B0FYFF8CB2/)

I had to solder the IN-OUT, and USB-OTG bridges to make sure that the sensor gets powered!

With that done, I tried to make my python code get working.


Obstacle 3: USB support on these boards and in general in ESP home is very limited. ESPhome does not have USB HID implementation, and I could not get it working with TinyUSB either.

Solution 3: I gave up on ESPhome, and went the Arduino route.

I ended up creating apogee_sensor_arduino_mqtt.cpp that uses MQTT to send the sensor info to my Home assistant. It might not be pretty, but does the job.
I flashed it from the Arduino IDE by connecting the board to my PC with the COM USB port.
