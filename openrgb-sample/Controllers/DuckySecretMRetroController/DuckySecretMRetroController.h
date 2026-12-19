/*---------------------------------------------------------*\
| DuckySecretMRetroController.h                             |
|                                                           |
|   Driver for the Ducky Secret M Retro mouse               |
|                                                           |
|   SAMPLE, written with an AI assistant. Not part of       |
|   OpenRGB and not for submission as it is: read           |
|   openrgb-sample/README.md first.             19 Dec 2026 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <hidapi.h>

/*---------------------------------------------------------*\
| Every transfer is one 64 byte report with no report ID.   |
| The mouse answers each with one 64 byte report.           |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_REPORT_SIZE            64

/*---------------------------------------------------------*\
| How long the mouse gets to answer.  It answers in about   |
| 2 ms, 12 ms for a session change and 55 ms for a save.    |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_REPLY_TIMEOUT_MS       500

/*---------------------------------------------------------*\
| Commands (report byte 0)                                  |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_CMD_DEVICE_QUERY       0x12
#define DUCKY_SECRET_M_RETRO_CMD_SESSION            0x41
#define DUCKY_SECRET_M_RETRO_CMD_SAVE               0x50
#define DUCKY_SECRET_M_RETRO_CMD_WRITE              0x51
#define DUCKY_SECRET_M_RETRO_CMD_READ               0x52
#define DUCKY_SECRET_M_RETRO_CMD_PAINT              0xC0

/*---------------------------------------------------------*\
| Sub-commands (report byte 1)                              |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_QUERY_FIRMWARE         0x20
#define DUCKY_SECRET_M_RETRO_SESSION_LEAVE          0x00
#define DUCKY_SECRET_M_RETRO_SESSION_CONFIG         0x01
#define DUCKY_SECRET_M_RETRO_SESSION_PAINT          0x02
#define DUCKY_SECRET_M_RETRO_SAVE_SETTINGS          0x55
#define DUCKY_SECRET_M_RETRO_SETTING_LIGHTING_MODE  0x28
#define DUCKY_SECRET_M_RETRO_PAINT_FILL             0x00
#define DUCKY_SECRET_M_RETRO_PAINT_LIGHTS           0x01
#define DUCKY_SECRET_M_RETRO_PAINT_SHOW_AT_ONCE     0xF0

/*---------------------------------------------------------*\
| A refusal starts with these two bytes                     |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_REFUSED_0              0xFF
#define DUCKY_SECRET_M_RETRO_REFUSED_1              0xAA

/*---------------------------------------------------------*\
| The mouse's own lighting modes, as the firmware numbers   |
| them.  It refuses every other value that was tried.       |
\*---------------------------------------------------------*/
enum
{
    DUCKY_SECRET_M_RETRO_MODE_COLOR_CYCLE           = 0x00,
    DUCKY_SECRET_M_RETRO_MODE_BREATHE               = 0x01,
    DUCKY_SECRET_M_RETRO_MODE_INTERACTIVE           = 0x02,
    DUCKY_SECRET_M_RETRO_MODE_STATIC                = 0x03,
    DUCKY_SECRET_M_RETRO_MODE_OFF                   = 0x04,
    DUCKY_SECRET_M_RETRO_MODE_COUNT                 = 0x05,
};

/*---------------------------------------------------------*\
| Where the lights are in a paint command.  Positions 3     |
| and 11 to 23 are accepted and light nothing.              |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_LIGHT_WHEEL            0
#define DUCKY_SECRET_M_RETRO_LIGHT_STRIP_1          1
#define DUCKY_SECRET_M_RETRO_LIGHT_STRIP_2          2
#define DUCKY_SECRET_M_RETRO_LIGHT_STRIP_3          4
#define DUCKY_SECRET_M_RETRO_LIGHT_STRIP_4          5
#define DUCKY_SECRET_M_RETRO_LIGHT_STRIP_5          6
#define DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_1      7
#define DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_2      8
#define DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_3      9
#define DUCKY_SECRET_M_RETRO_LIGHT_INDICATOR_4      10

#define DUCKY_SECRET_M_RETRO_LIGHT_COUNT            10

/*---------------------------------------------------------*\
| A paint command holds this many lights: four bytes each   |
| from byte 4 of a 64 byte report.                          |
\*---------------------------------------------------------*/
#define DUCKY_SECRET_M_RETRO_LIGHTS_PER_REPORT      15

/*---------------------------------------------------------*\
| What the driver knows about the mouse's session.  No read |
| tells the three states apart, so it starts out unknown.   |
\*---------------------------------------------------------*/
enum
{
    DUCKY_SECRET_M_RETRO_PAINTING_UNKNOWN           = 0,
    DUCKY_SECRET_M_RETRO_PAINTING_NO                = 1,
    DUCKY_SECRET_M_RETRO_PAINTING_YES               = 2,
};

/*---------------------------------------------------------*\
| One light in a paint command                              |
\*---------------------------------------------------------*/
struct ducky_secret_m_retro_light
{
    unsigned char   position;
    unsigned char   red;
    unsigned char   green;
    unsigned char   blue;
};

class DuckySecretMRetroController
{
public:
    DuckySecretMRetroController(hid_device* dev_handle, const char* path, std::string dev_name);
    ~DuckySecretMRetroController();

    std::string     GetDeviceLocation();
    std::string     GetNameString();
    std::string     GetFirmwareVersion();
    bool            IsSupported();

    bool            ReadMode(unsigned char* mode);
    void            SetMode(unsigned char mode);
    void            SaveMode(unsigned char mode);

    void            PaintLights(const ducky_secret_m_retro_light* lights, unsigned int count);
    void            PaintFill(unsigned char red, unsigned char green, unsigned char blue);

private:
    void            ReadFirmwareVersion();
    bool            IsPainting();
    bool            EnterConfigSession();
    bool            EnterPaintMode();
    bool            SendPaintCommand(const unsigned char* request);
    bool            SendCommand(const unsigned char* request, unsigned char* reply);
    bool            SendCommand(unsigned char command, unsigned char sub_command, unsigned char value);

    hid_device*     dev;
    std::string     location;
    std::string     name;
    std::string     version;
    bool            supported;
    int             painting;
};
