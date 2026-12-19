// A stand-in for hidapi, so the driver can be compiled and run with no device and no
// OpenRGB: check-reports.cpp defines these, records what the driver sends, and answers with
// what the real mouse answered in captures/probe.log.
#pragma once

#include <cstddef>

struct hid_device_;
typedef struct hid_device_ hid_device;

int  hid_write(hid_device* dev, const unsigned char* data, size_t length);
int  hid_read_timeout(hid_device* dev, unsigned char* data, size_t length, int milliseconds);
void hid_close(hid_device* dev);
