Problem: I have a barrel in my greenhouse, which I use to mix water with fertiliser for watering. I want to automate the refill. To make it safe I want redundant failsafes to stop the water then it is full.

Solution: Use a distance sensor with an ESPhome D1 mini to tell if the water level is high enough.
I used these as inspiration:
   * https://www.youtube.com/watch?v=js2DtOCz5Ok
   * https://community.home-assistant.io/t/d1-mini-and-distance-sensor-on-esphome/229490
   
Sensor: JSN-SR04T Distance Sensor https://www.amazon.de/-/en/ARCELI-JSN-SR04T-Integrated-Ultrasonic-Applicable/dp/B0CLS8B5LH/
Controler: D1 Mini https://www.amazon.de/-/en/ESP8266-NodeMCU-ESP8266-12F-Module-Memory-type-c/dp/B0D66LXTTK/
   
See the result in water-level-sensor.yaml.