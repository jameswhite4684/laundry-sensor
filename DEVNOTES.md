Drumwise Development Notes

This document contains engineering investigations, field debugging history, measurements, postmortems, and design rationale that would otherwise overwhelm configuration and implementation files.

Source files should contain:

What a setting does
Why a setting exists
References to relevant sections below

Historical investigations belong here.

I2C Scan Investigation
DW-02 accelerometer disappearance

Observed:

DW-02 worked on firmware 1.12.
DW-02 lost the accelerometer on firmware 1.13.
DW-02 recovered on firmware 1.14.

The only relevant change touching hardware between those versions was the boot-time I2C scan.

The scan performs roughly 112 beginTransmission/endTransmission operations before lis.begin().

Hypothesis:

The scan may wedge the bus or leave the I2C driver in an invalid state prior to sensor initialization.

Result:

A dedicated bisect switch was added:

#define I2C_SCAN_AT_BOOT

The switch exists for diagnosis, not functionality.

Changing this setting allows testing the exact same firmware build with and without the scan, isolating the scan as a variable without reverting firmware versions.