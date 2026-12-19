/*---------------------------------------------------------*\
| DuckySecretMRetroControllerDetect.cpp                     |
|                                                           |
|   Detector for the Ducky Secret M Retro mouse             |
|                                                           |
|   SAMPLE, written with an AI assistant. Not part of       |
|   OpenRGB and not for submission as it is: read           |
|   openrgb-sample/README.md first.             19 Dec 2026 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <hidapi.h>
#include "DetectionManager.h"
#include "DuckySecretMRetroController.h"
#include "LogManager.h"
#include "RGBController_DuckySecretMRetro.h"

/*---------------------------------------------------------*\
| Vendor ID.  Not the 0x04D9 of the Ducky keyboards in      |
| Controllers/DuckyKeyboardController.                      |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_VID            0x3233

/*---------------------------------------------------------*\
| Mouse product IDs                                         |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_PID            0x000B

/*---------------------------------------------------------*\
| The mouse has three HID interfaces.  The commands go to   |
| interface 1, a vendor collection with this usage page     |
| and usage.                                                |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_INTERFACE      1
#define DUCKY_SECRET_M_RETRO_USAGE_PAGE     0xFF00
#define DUCKY_SECRET_M_RETRO_USAGE          0x01

DetectedControllers DetectDuckySecretMRetroControllers(hid_device_info* info, const std::string& name)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        DuckySecretMRetroController* controller = new DuckySecretMRetroController(dev, info->path, name);

        /*-------------------------------------------------*\
        | Only the firmware version query has been sent.    |
        | A device that did not answer it is left alone.    |
        \*-------------------------------------------------*/
        if(controller->IsSupported())
        {
            RGBController_DuckySecretMRetro* rgb_controller = new RGBController_DuckySecretMRetro(controller);

            detected_controllers.push_back(rgb_controller);
        }
        else
        {
            LOG_INFO("[%s] No answer to the firmware version query, skipping", name.c_str());

            delete controller;
        }
    }

    return(detected_controllers);
}

REGISTER_HID_DETECTOR_IPU("Ducky Secret M Retro", DetectDuckySecretMRetroControllers, DUCKY_SECRET_M_RETRO_VID, DUCKY_SECRET_M_RETRO_PID, DUCKY_SECRET_M_RETRO_INTERFACE, DUCKY_SECRET_M_RETRO_USAGE_PAGE, DUCKY_SECRET_M_RETRO_USAGE);
