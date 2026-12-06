# ZeroNull CyborgTop Firmware
This is a fork of the very excellent [OSSM Lite firmware](https://fray-d.github.io/OSSM-Lite/) specifically for CyborgTop machines. This firmware supports the 'classic' CyborgTop models and, whilst it'll work with the CyborgTop 360, there's no rotation support (yet!).

## What's new?
This firmware adds a few tweaks on top of the OSSM Lite firmware:
 - Support for homing with the CyborgTop mag switch
 - A few safety features:
   - Requires speed to be set to zero before starting a pattern
   - Smoothly returns to 'min' when entering the pattern menu
- A new 'User Calibration' mode to quickly set your Min and Max with minimal messing around

## What's planned?
I've got a few other features in mind:
 - Menu overhaul to make things quicker and easier to navigate
- A proper user guide for non-techies
 - HTTP API to sit alongside BLE
 - CyborgTop 360 support (when I get my hands on one!)

## Getting Started
The [docs/step_by_step.html](docs/step_by_step.html) page covers everything you need to do to modify your existing machine, and to flash the firmware to an OSSM board. Head over there and follow the guide!

## Questions? Suggestions? Improvements?
You'll find my contact details at https://zeronull.io