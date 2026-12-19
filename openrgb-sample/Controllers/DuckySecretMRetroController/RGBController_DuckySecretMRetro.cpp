/*---------------------------------------------------------*\
| RGBController_DuckySecretMRetro.cpp                       |
|                                                           |
|   RGBController for the Ducky Secret M Retro mouse        |
|                                                           |
|   SAMPLE, written with an AI assistant. Not part of       |
|   OpenRGB and not for submission as it is: read           |
|   openrgb-sample/README.md first.             19 Dec 2026 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_DuckySecretMRetro.h"

/*---------------------------------------------------------*\
| Mode value for Direct.  The firmware's own modes are 0 to |
| 4 and fit in a byte, so this cannot be one of them.       |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_MODE_DIRECT    0xFFFF

/*---------------------------------------------------------*\
| The lights in the order OpenRGB lists them, with the      |
| position each has in a paint command                      |
\*---------------------------------------------------------*/
typedef struct
{
    const char*     name;
    unsigned char   position;
} ducky_secret_m_retro_led;

static const ducky_secret_m_retro_led led_list[DUCKY_SECRET_M_RETRO_LIGHT_COUNT] =
{
    { "Scroll Wheel",       DUCKY_SECRET_M_RETRO_LIGHT_WHEEL        },
    { "Side Strip 1",       DUCKY_SECRET_M_RETRO_LIGHT_STRIP_1      },
    { "Side Strip 2",       DUCKY_SECRET_M_RETRO_LIGHT_STRIP_2      },
    { "Side Strip 3",       DUCKY_SECRET_M_RETRO_LIGHT_STRIP_3      },
    { "Side Strip 4",       DUCKY_SECRET_M_RETRO_LIGHT_STRIP_4      },
    { "Side Strip 5",       DUCKY_SECRET_M_RETRO_LIGHT_STRIP_5      },
    { "DPI Indicator 1",    DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_1  },
    { "DPI Indicator 2",    DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_2  },
    { "DPI Indicator 3",    DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_3  },
    { "DPI Indicator 4",    DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_4  },
};

/**------------------------------------------------------------------*\
    @name Ducky Secret M Retro
    @category Mouse
    @type USB
    @save :white_check_mark:
    @direct :white_check_mark:
    @effects :white_check_mark:
    @detectors DetectDuckySecretMRetroControllers
    @comment Direct paints the lights and cannot be saved in the mouse.
    The five built-in modes take no color, speed or brightness from the
    computer.  In Direct the DPI indicator on the underside shows only
    what is painted on it.
\*-------------------------------------------------------------------*/

RGBController_DuckySecretMRetro::RGBController_DuckySecretMRetro(DuckySecretMRetroController* controller_ptr)
{
    controller                      = controller_ptr;

    name                            = controller->GetNameString();
    vendor                          = "Ducky";
    description                     = "Ducky Secret M Retro Device";
    type                            = DEVICE_TYPE_MOUSE;
    location                        = controller->GetDeviceLocation();
    version                         = controller->GetFirmwareVersion();

    /*-----------------------------------------------------*\
    | Direct paints the lights through the C0 commands.     |
    | Nothing about it is stored in the mouse.              |
    \*-----------------------------------------------------*/
    mode Direct;
    Direct.name                     = "Direct";
    Direct.value                    = DUCKY_SECRET_M_RETRO_MODE_DIRECT;
    Direct.flags                    = MODE_FLAG_HAS_PER_LED_COLOR;
    Direct.color_mode               = MODE_COLORS_PER_LED;
    modes.push_back(Direct);

    /*-----------------------------------------------------*\
    | The mouse's own modes, in the order its DPI + middle  |
    | click shortcut steps through them.  No way to set     |
    | their color, speed or brightness is known.            |
    \*-----------------------------------------------------*/
    mode SpectrumCycle;
    SpectrumCycle.name              = "Spectrum Cycle";
    SpectrumCycle.value             = DUCKY_SECRET_M_RETRO_MODE_COLOR_CYCLE;
    SpectrumCycle.flags             = MODE_FLAG_MANUAL_SAVE;
    SpectrumCycle.color_mode        = MODE_COLORS_NONE;
    modes.push_back(SpectrumCycle);

    mode Breathing;
    Breathing.name                  = "Breathing";
    Breathing.value                 = DUCKY_SECRET_M_RETRO_MODE_BREATHE;
    Breathing.flags                 = MODE_FLAG_MANUAL_SAVE;
    Breathing.color_mode            = MODE_COLORS_NONE;
    modes.push_back(Breathing);

    mode Reactive;
    Reactive.name                   = "Reactive";
    Reactive.value                  = DUCKY_SECRET_M_RETRO_MODE_INTERACTIVE;
    Reactive.flags                  = MODE_FLAG_MANUAL_SAVE;
    Reactive.color_mode             = MODE_COLORS_NONE;
    modes.push_back(Reactive);

    mode Static;
    Static.name                     = "Static";
    Static.value                    = DUCKY_SECRET_M_RETRO_MODE_STATIC;
    Static.flags                    = MODE_FLAG_MANUAL_SAVE;
    Static.color_mode               = MODE_COLORS_NONE;
    modes.push_back(Static);

    mode Off;
    Off.name                        = "Off";
    Off.value                       = DUCKY_SECRET_M_RETRO_MODE_OFF;
    Off.flags                       = MODE_FLAG_MANUAL_SAVE;
    Off.color_mode                  = MODE_COLORS_NONE;
    modes.push_back(Off);

    /*-----------------------------------------------------*\
    | Start on the mode the mouse has saved, so the list    |
    | shows what the mouse is doing.  This only reads.      |
    \*-----------------------------------------------------*/
    unsigned char saved_mode;

    if(controller->ReadMode(&saved_mode))
    {
        for(std::size_t mode_idx = 0; mode_idx < modes.size(); mode_idx++)
        {
            if(modes[mode_idx].value == (int)saved_mode)
            {
                active_mode         = (int)mode_idx;
                break;
            }
        }
    }

    SetupZones();
}

RGBController_DuckySecretMRetro::~RGBController_DuckySecretMRetro()
{
    Shutdown();

    delete controller;
}

void RGBController_DuckySecretMRetro::SetupZones()
{
    /*-----------------------------------------------------*\
    | One light under the scroll wheel                      |
    \*-----------------------------------------------------*/
    zone wheel_zone;
    wheel_zone.name                 = "Scroll Wheel";
    wheel_zone.type                 = ZONE_TYPE_SINGLE;
    wheel_zone.leds_min             = 1;
    wheel_zone.leds_max             = 1;
    wheel_zone.leds_count           = 1;
    zones.push_back(wheel_zone);

    /*-----------------------------------------------------*\
    | One light guide that wraps around the back of the     |
    | mouse, lit from five places.  1 is the end on the     |
    | thumb button side, 5 the front end of the other side. |
    \*-----------------------------------------------------*/
    zone strip_zone;
    strip_zone.name                 = "Side Strip";
    strip_zone.type                 = ZONE_TYPE_LINEAR;
    strip_zone.leds_min             = 5;
    strip_zone.leds_max             = 5;
    strip_zone.leds_count           = 5;
    zones.push_back(strip_zone);

    /*-----------------------------------------------------*\
    | Four segments on the underside.  The mouse shows the  |
    | DPI step on them in its own modes and leaves them to  |
    | the computer in paint mode.                           |
    \*-----------------------------------------------------*/
    zone indicator_zone;
    indicator_zone.name             = "DPI Indicator";
    indicator_zone.type             = ZONE_TYPE_LINEAR;
    indicator_zone.leds_min         = 4;
    indicator_zone.leds_max         = 4;
    indicator_zone.leds_count       = 4;
    zones.push_back(indicator_zone);

    for(unsigned int led_idx = 0; led_idx < DUCKY_SECRET_M_RETRO_LIGHT_COUNT; led_idx++)
    {
        led new_led;
        new_led.name                = led_list[led_idx].name;
        new_led.value               = led_list[led_idx].position;
        leds.push_back(new_led);
    }

    SetupColors();
}

void RGBController_DuckySecretMRetro::DeviceUpdateLEDs()
{
    ducky_secret_m_retro_light lights[DUCKY_SECRET_M_RETRO_LIGHT_COUNT];

    /*-----------------------------------------------------*\
    | Only Direct has per-LED colors                        |
    \*-----------------------------------------------------*/
    if(modes[active_mode].value != DUCKY_SECRET_M_RETRO_MODE_DIRECT)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | All ten lights go in one paint command                |
    \*-----------------------------------------------------*/
    for(unsigned int led_idx = 0; led_idx < DUCKY_SECRET_M_RETRO_LIGHT_COUNT; led_idx++)
    {
        lights[led_idx].position    = (unsigned char)leds[led_idx].value;
        lights[led_idx].red         = RGBGetRValue(colors[led_idx]);
        lights[led_idx].green       = RGBGetGValue(colors[led_idx]);
        lights[led_idx].blue        = RGBGetBValue(colors[led_idx]);
    }

    controller->PaintLights(lights, DUCKY_SECRET_M_RETRO_LIGHT_COUNT);
}

void RGBController_DuckySecretMRetro::DeviceUpdateZoneLEDs(int /*zone*/)
{
    DeviceUpdateLEDs();
}

void RGBController_DuckySecretMRetro::DeviceUpdateSingleLED(int /*led*/)
{
    DeviceUpdateLEDs();
}

void RGBController_DuckySecretMRetro::DeviceUpdateMode()
{
    if(modes[active_mode].value == DUCKY_SECRET_M_RETRO_MODE_DIRECT)
    {
        DeviceUpdateLEDs();
        return;
    }

    controller->SetMode((unsigned char)modes[active_mode].value);
}

void RGBController_DuckySecretMRetro::DeviceSaveMode()
{
    /*-----------------------------------------------------*\
    | A painted frame cannot be saved.  The mouse stores    |
    | only which of its own modes to run.                   |
    \*-----------------------------------------------------*/
    if(modes[active_mode].value == DUCKY_SECRET_M_RETRO_MODE_DIRECT)
    {
        return;
    }

    controller->SaveMode((unsigned char)modes[active_mode].value);
}
