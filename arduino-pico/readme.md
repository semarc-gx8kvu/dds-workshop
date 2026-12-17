# Pico Code to Control DDS

The Pico and DDS should be wired up as follows:

![Pico DDS Wiring Layout](../img/dds-pico-layout.png)

Load the Blackpool_AD9850.ino file in the subfolder into the Arduino IDE, build and upload to the Pico.

This can be tested using the Arduino IDE serial monitor and sending commands (formatted as json). For example:

```
{“targetFrequency”: 7074000}
```
