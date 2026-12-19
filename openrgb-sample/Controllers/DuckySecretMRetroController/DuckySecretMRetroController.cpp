/*---------------------------------------------------------*\
| DuckySecretMRetroController.cpp                           |
|                                                           |
|   Driver for the Ducky Secret M Retro mouse               |
|                                                           |
|   SAMPLE, written with an AI assistant. Not part of       |
|   OpenRGB and not for submission as it is: read           |
|   openrgb-sample/README.md first.             19 Dec 2026 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstring>
#include "DuckySecretMRetroController.h"

/*---------------------------------------------------------*\
| The mouse speaks a subset of the protocol of the Ducky    |
| One Series keyboards (DuckyOneSeriesController).  It has  |
| three states:                                             |
|                                                           |
|   no session      runs its saved lighting mode and        |
|                   refuses every write                     |
|   config session  41 01.  Takes settings.  They last      |
|                   until the session ends unless 50 55     |
|                   saves them                              |
|   paint mode      41 02.  The lights go dark and take     |
|                   colors from C0 commands                 |
|                                                           |
| 41 00 leaves either and the mouse goes back to what it    |
| has saved.  A mode that was set and not saved stays up    |
| only while the config session does, and a painted frame   |
| only while paint mode does, so the driver leaves the      |
| mouse in the session it last used.                        |
|                                                           |
| Every report this driver sends, in the state it sends it  |
| in, is one that captures/probe.log shows the mouse        |
| answering.  That is why it goes from paint mode to a      |
| config session by way of 41 00.                           |
\*---------------------------------------------------------*/

DuckySecretMRetroController::DuckySecretMRetroController(hid_device* dev_handle, const char* path, std::string dev_name)
{
    dev         = dev_handle;
    location    = path;
    name        = dev_name;
    supported   = false;
    painting    = DUCKY_SECRET_M_RETRO_PAINTING_UNKNOWN;

    ReadFirmwareVersion();
}

DuckySecretMRetroController::~DuckySecretMRetroController()
{
    /*-----------------------------------------------------*\
    | The session is left as it is: leaving it would put    |
    | the saved mode back over what the user chose          |
    \*-----------------------------------------------------*/
    hid_close(dev);
}

std::string DuckySecretMRetroController::GetDeviceLocation()
{
    return("HID: " + location);
}

std::string DuckySecretMRetroController::GetNameString()
{
    return(name);
}

std::string DuckySecretMRetroController::GetFirmwareVersion()
{
    return(version);
}

bool DuckySecretMRetroController::IsSupported()
{
    return(supported);
}

/*---------------------------------------------------------*\
| 12 20 reads the firmware version: UTF-16, low byte first, |
| from byte 8 of the reply.  A device that does not answer  |
| it is not one this driver knows how to talk to.           |
\*---------------------------------------------------------*/
void DuckySecretMRetroController::ReadFirmwareVersion()
{
    unsigned char usb_buf[DUCKY_SECRET_M_RETRO_REPORT_SIZE];
    unsigned char reply[DUCKY_SECRET_M_RETRO_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0]  = DUCKY_SECRET_M_RETRO_CMD_DEVICE_QUERY;
    usb_buf[1]  = DUCKY_SECRET_M_RETRO_QUERY_FIRMWARE;

    if(!SendCommand(usb_buf, reply))
    {
        return;
    }

    for(unsigned int idx = 8; (idx + 1) < DUCKY_SECRET_M_RETRO_REPORT_SIZE; idx += 2)
    {
        if((reply[idx] == 0x00 && reply[idx + 1] == 0x00) || (reply[idx] == 0xFF && reply[idx + 1] == 0xFF))
        {
            break;
        }

        version += (reply[idx + 1] == 0x00 && reply[idx] < 0x80) ? (char)reply[idx] : '?';
    }

    supported   = true;
}

/*---------------------------------------------------------*\
| 52 28 reads the lighting mode from byte 4 of the reply.   |
| Inside a config session that is the mode showing, saved   |
| or not.  Outside one it is the saved mode, in paint mode  |
| too.                                                      |
\*---------------------------------------------------------*/
bool DuckySecretMRetroController::ReadMode(unsigned char* mode)
{
    unsigned char usb_buf[DUCKY_SECRET_M_RETRO_REPORT_SIZE];
    unsigned char reply[DUCKY_SECRET_M_RETRO_REPORT_SIZE];

    if(!supported)
    {
        return(false);
    }

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0]  = DUCKY_SECRET_M_RETRO_CMD_READ;
    usb_buf[1]  = DUCKY_SECRET_M_RETRO_SETTING_LIGHTING_MODE;

    if(!SendCommand(usb_buf, reply) || reply[4] >= DUCKY_SECRET_M_RETRO_MODE_COUNT)
    {
        return(false);
    }

    *mode       = reply[4];

    return(true);
}

/*---------------------------------------------------------*\
| Shows one of the mouse's own lighting modes without       |
| saving it: config session, then 51 28 00 00 <mode>.  The  |
| light changes at once.  The session is left open, because |
| 41 00 would put the saved mode back.                      |
\*---------------------------------------------------------*/
void DuckySecretMRetroController::SetMode(unsigned char mode)
{
    if(!supported || mode >= DUCKY_SECRET_M_RETRO_MODE_COUNT)
    {
        return;
    }

    if(!EnterConfigSession())
    {
        return;
    }

    SendCommand(DUCKY_SECRET_M_RETRO_CMD_WRITE, DUCKY_SECRET_M_RETRO_SETTING_LIGHTING_MODE, mode);
}

/*---------------------------------------------------------*\
| Shows a lighting mode and saves it in the mouse: config   |
| session, 51 28 00 00 <mode>, 50 55, 41 00.  50 55 saves   |
| every setting as it stands in the session, so nothing     |
| else is written in between.  The mode is sent again here  |
| so that the save does not depend on what came before.     |
\*---------------------------------------------------------*/
void DuckySecretMRetroController::SaveMode(unsigned char mode)
{
    if(!supported || mode >= DUCKY_SECRET_M_RETRO_MODE_COUNT)
    {
        return;
    }

    if(!EnterConfigSession())
    {
        return;
    }

    if(SendCommand(DUCKY_SECRET_M_RETRO_CMD_WRITE, DUCKY_SECRET_M_RETRO_SETTING_LIGHTING_MODE, mode))
    {
        SendCommand(DUCKY_SECRET_M_RETRO_CMD_SAVE, DUCKY_SECRET_M_RETRO_SAVE_SETTINGS, 0x00);
    }

    /*-----------------------------------------------------*\
    | Leave the session whether or not the save went        |
    | through, so the mouse shows what it has saved         |
    \*-----------------------------------------------------*/
    SendCommand(DUCKY_SECRET_M_RETRO_CMD_SESSION, DUCKY_SECRET_M_RETRO_SESSION_LEAVE, 0x00);
}

/*---------------------------------------------------------*\
| C0 01 <count> 00, then four bytes for each light:         |
| position, red, green, blue.  A light that is not named    |
| keeps its color.                                          |
\*---------------------------------------------------------*/
void DuckySecretMRetroController::PaintLights(const ducky_secret_m_retro_light* lights, unsigned int count)
{
    unsigned char usb_buf[DUCKY_SECRET_M_RETRO_REPORT_SIZE];

    if(!supported || count > DUCKY_SECRET_M_RETRO_LIGHTS_PER_REPORT)
    {
        return;
    }

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0]  = DUCKY_SECRET_M_RETRO_CMD_PAINT;
    usb_buf[1]  = DUCKY_SECRET_M_RETRO_PAINT_LIGHTS;
    usb_buf[2]  = (unsigned char)count;

    for(unsigned int light_idx = 0; light_idx < count; light_idx++)
    {
        usb_buf[4 + (light_idx * 4)]    = lights[light_idx].position;
        usb_buf[5 + (light_idx * 4)]    = lights[light_idx].red;
        usb_buf[6 + (light_idx * 4)]    = lights[light_idx].green;
        usb_buf[7 + (light_idx * 4)]    = lights[light_idx].blue;
    }

    SendPaintCommand(usb_buf);
}

/*---------------------------------------------------------*\
| C0 00 00 00 <red> <green> <blue> fills every light, the   |
| DPI indicator included                                    |
\*---------------------------------------------------------*/
void DuckySecretMRetroController::PaintFill(unsigned char red, unsigned char green, unsigned char blue)
{
    unsigned char usb_buf[DUCKY_SECRET_M_RETRO_REPORT_SIZE];

    if(!supported)
    {
        return;
    }

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0]  = DUCKY_SECRET_M_RETRO_CMD_PAINT;
    usb_buf[1]  = DUCKY_SECRET_M_RETRO_PAINT_FILL;
    usb_buf[4]  = red;
    usb_buf[5]  = green;
    usb_buf[6]  = blue;

    SendPaintCommand(usb_buf);
}

/*---------------------------------------------------------*\
| Whether the mouse is in paint mode.  No read says so, but |
| the mouse takes a paint command for no lights (C0 01 00   |
| 00) only in paint mode, and that command changes nothing. |
| The driver asks once, the first time it needs to know,    |
| because another program or an earlier run may have left   |
| the mouse painting.  After that it keeps count itself.    |
\*---------------------------------------------------------*/
bool DuckySecretMRetroController::IsPainting()
{
    if(painting == DUCKY_SECRET_M_RETRO_PAINTING_UNKNOWN)
    {
        painting    = SendCommand(DUCKY_SECRET_M_RETRO_CMD_PAINT, DUCKY_SECRET_M_RETRO_PAINT_LIGHTS, 0x00) ? DUCKY_SECRET_M_RETRO_PAINTING_YES : DUCKY_SECRET_M_RETRO_PAINTING_NO;
    }

    return(painting == DUCKY_SECRET_M_RETRO_PAINTING_YES);
}

/*---------------------------------------------------------*\
| 41 01 opens a config session.  From paint mode the driver |
| leaves with 41 00 first: the saved mode shows for a       |
| moment, and every step is one the capture has.            |
\*---------------------------------------------------------*/
bool DuckySecretMRetroController::EnterConfigSession()
{
    if(IsPainting())
    {
        if(!SendCommand(DUCKY_SECRET_M_RETRO_CMD_SESSION, DUCKY_SECRET_M_RETRO_SESSION_LEAVE, 0x00))
        {
            return(false);
        }
    }

    painting    = DUCKY_SECRET_M_RETRO_PAINTING_NO;

    return(SendCommand(DUCKY_SECRET_M_RETRO_CMD_SESSION, DUCKY_SECRET_M_RETRO_SESSION_CONFIG, 0x00));
}

/*---------------------------------------------------------*\
| 41 02 enters paint mode and blanks the lights.  Then      |
| C0 F0 00 00 01 makes every paint command show at once.    |
| A mouse that is already painting keeps its picture: only  |
| the C0 F0 is sent.                                        |
\*---------------------------------------------------------*/
bool DuckySecretMRetroController::EnterPaintMode()
{
    if(!IsPainting())
    {
        if(!SendCommand(DUCKY_SECRET_M_RETRO_CMD_SESSION, DUCKY_SECRET_M_RETRO_SESSION_PAINT, 0x00))
        {
            return(false);
        }
    }

    painting    = DUCKY_SECRET_M_RETRO_PAINTING_YES;

    return(SendCommand(DUCKY_SECRET_M_RETRO_CMD_PAINT, DUCKY_SECRET_M_RETRO_PAINT_SHOW_AT_ONCE, 0x01));
}

/*---------------------------------------------------------*\
| Sends a paint command, entering paint mode first when the |
| mouse is not known to be in it.  If the mouse refuses a   |
| paint command the driver thought it would take, something |
| else ended paint mode: find out again, enter it, and send |
| the command once more.                                    |
\*---------------------------------------------------------*/
bool DuckySecretMRetroController::SendPaintCommand(const unsigned char* request)
{
    unsigned char reply[DUCKY_SECRET_M_RETRO_REPORT_SIZE];

    if(painting == DUCKY_SECRET_M_RETRO_PAINTING_YES)
    {
        if(SendCommand(request, reply))
        {
            return(true);
        }

        painting    = DUCKY_SECRET_M_RETRO_PAINTING_UNKNOWN;
    }

    if(!EnterPaintMode())
    {
        painting    = DUCKY_SECRET_M_RETRO_PAINTING_UNKNOWN;

        return(false);
    }

    return(SendCommand(request, reply));
}

/*---------------------------------------------------------*\
| A command that is its two bytes and one value in byte 4   |
\*---------------------------------------------------------*/
bool DuckySecretMRetroController::SendCommand(unsigned char command, unsigned char sub_command, unsigned char value)
{
    unsigned char usb_buf[DUCKY_SECRET_M_RETRO_REPORT_SIZE];
    unsigned char reply[DUCKY_SECRET_M_RETRO_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0]  = command;
    usb_buf[1]  = sub_command;
    usb_buf[4]  = value;

    return(SendCommand(usb_buf, reply));
}

/*---------------------------------------------------------*\
| Sends one report and waits for the mouse's answer to it.  |
| Returns false when the mouse refuses or does not answer.  |
|                                                           |
| The interface has no report IDs, so hidapi takes the 64   |
| bytes after a leading zero.                               |
|                                                           |
| An accepted command comes back with its first two bytes.  |
| A refused one comes back as FF AA 00 00 and then the      |
| start of what was sent.  Anything else in the queue       |
| answers something sent earlier and is dropped.            |
\*---------------------------------------------------------*/
bool DuckySecretMRetroController::SendCommand(const unsigned char* request, unsigned char* reply)
{
    unsigned char                           usb_buf[DUCKY_SECRET_M_RETRO_REPORT_SIZE + 1];
    std::chrono::steady_clock::time_point   deadline;

    while(hid_read_timeout(dev, reply, DUCKY_SECRET_M_RETRO_REPORT_SIZE, 0) > 0)
    {
    }

    usb_buf[0]  = 0x00;
    memcpy(&usb_buf[1], request, DUCKY_SECRET_M_RETRO_REPORT_SIZE);

    if(hid_write(dev, usb_buf, sizeof(usb_buf)) < 0)
    {
        return(false);
    }

    deadline    = std::chrono::steady_clock::now() + std::chrono::milliseconds(DUCKY_SECRET_M_RETRO_REPLY_TIMEOUT_MS);

    while(true)
    {
        int time_left   = (int)std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();

        if(time_left <= 0)
        {
            return(false);
        }

        int bytes_read  = hid_read_timeout(dev, reply, DUCKY_SECRET_M_RETRO_REPORT_SIZE, time_left);

        if(bytes_read < 0)
        {
            return(false);
        }

        if(bytes_read != DUCKY_SECRET_M_RETRO_REPORT_SIZE)
        {
            continue;
        }

        if(reply[0] == request[0] && reply[1] == request[1])
        {
            return(true);
        }

        if(reply[0] == DUCKY_SECRET_M_RETRO_REFUSED_0 && reply[1] == DUCKY_SECRET_M_RETRO_REFUSED_1 && reply[4] == request[0] && reply[5] == request[1])
        {
            return(false);
        }
    }
}
