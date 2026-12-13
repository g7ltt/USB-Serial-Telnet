<p align="center">
  <img src="USB-Serial-Telnet.sch.png" />
</p>

This circuit uses a Wemos D1 Mini ESP8266 to provide both a USB and a telnet interface to a serial port. It was originally created to allow me to connect to my [MGH80](https://mygeekyhobby.com/2026/03/07/mgh-80-the-arduino-of-the-80s/) single board computer. It could be used for anything that has a TTL serial port on it (tested on an MFJ TNC1278). Bear in mind that the ESP8266 is a 3.3 volt device and so appropriate level shifting will be required. For a 5V TTL interface the circuit diagram found here will suffice. For a 12V device you'll need something a little better.

The firmware for the ESP8266 also has an NPN transistor on it.  The purpose of the NPN is to pull the reset line on the attached device after 5 minutes of incoming inactivity. In my case I envisioned putting the MGH80 online for anyone to use. Likely the MGH80 would be abandoned by the user and left in an unknown condition.
The reset will put the computer back into the Monitor ROM interface.

Be aware that there is no throttling of speed when pasting instructions into the interface. Pasting in code chunks for execution seems to render gibberish in the Monitor ROM interface. I would assume that throttling the input speed would solve this?

To use this device, telnet to the IP address issued to it by your DHCP server. Alternatively one can connect to the serial device this interface is attached to via the USB port that the D1 creates eg /dev/ttyUSB0 (or COM1 etc). 

The welcome screen appears only when the ESP8266 is reset.

Schematic and PCB files in Eagle format (one day I'll learn KiCAD!).
