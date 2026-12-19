/*---------------------------------------------------------*\
| RGBController_DuckySecretMRetro.h                         |
|                                                           |
|   RGBController for the Ducky Secret M Retro mouse        |
|                                                           |
|   SAMPLE, written with an AI assistant. Not part of       |
|   OpenRGB and not for submission as it is: read           |
|   openrgb-sample/README.md first.             19 Dec 2026 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "RGBController.h"
#include "DuckySecretMRetroController.h"

class RGBController_DuckySecretMRetro : public RGBController
{
public:
    RGBController_DuckySecretMRetro(DuckySecretMRetroController* controller_ptr);
    ~RGBController_DuckySecretMRetro();

    void        SetupZones();

    void        DeviceUpdateLEDs();
    void        DeviceUpdateZoneLEDs(int zone);
    void        DeviceUpdateSingleLED(int led);

    void        DeviceUpdateMode();
    void        DeviceSaveMode();

private:
    DuckySecretMRetroController* controller;
};
