// Checks the reports the sample driver sends against the exchanges captured from a real
// Ducky Secret M Retro (firmware V1.00.07). No device and no OpenRGB are involved: hidapi is
// replaced by the replay below.
//
//   test/run.sh        builds this and runs it
//
// The replay is not a model of the mouse. It keeps the one thing the capture's own state
// column is built from, which session the accepted 41 xx commands have put the mouse in, and
// answers each report with what the real mouse answered to those same 64 bytes in that state
// (vectors/all-exchanges.txt). A report the mouse was never sent in that state fails the run.
// So a pass says two things: the driver's bytes are bytes the mouse has taken, and the driver
// does the right thing with the mouse's real answers.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "DuckySecretMRetroController.h"

typedef std::vector<unsigned char> Report;

static int failures = 0;

static void expect(bool ok, const std::string& what)
{
    if(!ok)
    {
        printf("FAIL  %s\n", what.c_str());
        failures++;
    }
}

static Report from_hex(const std::string& hex)
{
    Report bytes;
    for(size_t i = 0; i + 1 < hex.size(); i += 2)
    {
        bytes.push_back((unsigned char)strtoul(hex.substr(i, 2).c_str(), nullptr, 16));
    }
    return bytes;
}

static std::string to_hex(const Report& report)
{
    std::string text;
    size_t      length = report.size();
    char        byte[4];

    while(length > 2 && report[length - 1] == 0x00)
    {
        length--;
    }
    for(size_t i = 0; i < length; i++)
    {
        snprintf(byte, sizeof(byte), "%02x ", report[i]);
        text += byte;
    }
    return text;
}

struct Exchange
{
    std::string state;
    Report      request;
    Report      reply;
};

// state + request -> the reply the mouse gave the first time, from vectors/all-exchanges.txt
static std::map<std::pair<std::string, Report>, Report> captured;
// name -> exchange, from vectors/protocol-vectors.txt
static std::map<std::string, Exchange>                  vectors;

static const Exchange& vec(const std::string& name)
{
    static const Exchange none;

    if(vectors.count(name) == 0)
    {
        expect(false, "the vectors have no exchange named " + name);
        return none;
    }
    return vectors.at(name);
}

struct hid_device_
{
    std::string         state           = "idle";
    std::vector<Report> sent;
    std::deque<Report>  waiting;
    Report              mode_reply;             // the captured answer to 52 28 to give
    Report              noise;                  // a report to deliver ahead of every answer
    bool                answers         = true;
    bool                closed          = false;
};

int hid_write(hid_device* dev, const unsigned char* data, size_t length)
{
    expect(length == 65 && data[0] == 0x00, "a report is written as a zero and then its 64 bytes");

    Report request(data + 1, data + length);
    dev->sent.push_back(request);

    if(!dev->answers)
    {
        return (int)length;
    }

    Report reply;

    if(request[0] == 0x52 && request[1] == 0x28 && !dev->mode_reply.empty())
    {
        reply = dev->mode_reply;
    }
    else if(captured.count(std::make_pair(dev->state, request)))
    {
        reply = captured.at(std::make_pair(dev->state, request));
    }
    else if(request[0] == 0x12 && captured.count(std::make_pair(std::string("idle"), request)))
    {
        // The capture asked the 12 xx questions outside a session only. It shows other reads
        // answering alike in all three states, so the same answer is given in any state.
        reply = captured.at(std::make_pair(std::string("idle"), request));
    }
    else
    {
        expect(false, "the driver sent something the capture never sent the mouse in state " + dev->state + ": " + to_hex(request));
        return (int)length;
    }

    if(reply[0] == 0x41 && reply[1] == request[1])
    {
        dev->state = request[1] == 0x00 ? "idle" : request[1] == 0x01 ? "config" : "paint";
    }

    if(!dev->noise.empty())
    {
        dev->waiting.push_back(dev->noise);
    }
    dev->waiting.push_back(reply);

    return (int)length;
}

int hid_read_timeout(hid_device* dev, unsigned char* data, size_t length, int /*milliseconds*/)
{
    if(dev->waiting.empty())
    {
        return 0;
    }

    Report report = dev->waiting.front();
    dev->waiting.pop_front();

    size_t count = report.size() < length ? report.size() : length;
    memcpy(data, report.data(), count);
    return (int)count;
}

void hid_close(hid_device* dev)
{
    dev->closed = true;
}

// What the driver sent after the firmware version query, against the named vectors' requests.
static void expect_sent(const hid_device& device, size_t from, const std::vector<std::string>& names, const std::string& what)
{
    expect(device.sent.size() == from + names.size(), what + ": expected " + std::to_string(names.size()) + " reports, got " + std::to_string(device.sent.size() - from));

    for(size_t i = 0; i < names.size() && from + i < device.sent.size(); i++)
    {
        expect(device.sent[from + i] == vec(names[i]).request, what + ": report " + std::to_string(i + 1) + " should be " + names[i] + ", was " + to_hex(device.sent[from + i]));
    }
}

static bool load(const char* all_path, const char* named_path)
{
    std::ifstream all(all_path);
    std::ifstream named(named_path);
    std::string   line;

    if(!all || !named)
    {
        return false;
    }

    while(std::getline(all, line))
    {
        if(line.empty() || line[0] == '#')
        {
            continue;
        }

        std::istringstream  fields(line);
        std::string         state, first_line, times, request, reply;
        fields >> state >> first_line >> times >> request >> reply;

        // The first answer wins where the mouse gave several: only 52 28 and 51 00 did, and
        // the checks choose the 52 28 answer themselves.
        captured.insert(std::make_pair(std::make_pair(state, from_hex(request)), from_hex(reply)));
    }

    while(std::getline(named, line))
    {
        if(line.empty() || line[0] == '#')
        {
            continue;
        }

        std::istringstream  fields(line);
        std::string         name, state, log_line, request, reply;
        fields >> name >> state >> log_line >> request >> reply;

        vectors[name] = Exchange{ state, from_hex(request), from_hex(reply) };
    }

    return !captured.empty() && !vectors.empty();
}

int main(int argc, char** argv)
{
    if(argc != 3 || !load(argv[1], argv[2]))
    {
        printf("usage: check-reports <all-exchanges.txt> <protocol-vectors.txt>\n");
        return 2;
    }

    const char* mode_names[DUCKY_SECRET_M_RETRO_MODE_COUNT] = { "color-cycle", "breathe", "interactive", "static", "off" };

    // Finding the mouse sends the firmware version query and nothing else, and reads the
    // version out of the real reply.
    {
        hid_device device;
        {
            DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");

            expect_sent(device, 0, { "read-firmware-version" }, "finding the mouse");
            expect(controller.IsSupported(), "a mouse that answers the version query is supported");
            expect(controller.GetFirmwareVersion() == "V1.00.07", "the version is read from the reply, got \"" + controller.GetFirmwareVersion() + "\"");
        }
        expect(device.closed, "the device is closed when the driver goes away");
    }

    // The saved mode is byte 4 of the answer to 52 28. Another report arriving first is not
    // taken for the answer.
    {
        const std::pair<const char*, unsigned char> replies[] = { { "read-mode-breathe", DUCKY_SECRET_M_RETRO_MODE_BREATHE }, { "read-mode-static", DUCKY_SECRET_M_RETRO_MODE_STATIC } };

        for(const std::pair<const char*, unsigned char>& row : replies)
        {
            hid_device                  device;
            DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");
            unsigned char               mode = 0xEE;

            device.mode_reply = vec(row.first).reply;
            device.noise      = vec("read-dpi").reply;

            expect(controller.ReadMode(&mode) && mode == row.second, std::string(row.first) + ": the mode read is " + std::to_string(row.second) + ", got " + std::to_string(mode));
            expect_sent(device, 1, { row.first }, row.first);
        }
    }

    // Each mode: showing it is a config session and the mode, with no save and the session
    // left open. Saving it is the sequence the capture saved with.
    for(unsigned char mode = 0; mode < DUCKY_SECRET_M_RETRO_MODE_COUNT; mode++)
    {
        hid_device                  device;
        DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");
        std::string                 set = std::string("set-mode-") + mode_names[mode];

        controller.SetMode(mode);
        expect_sent(device, 1, { "paint-no-lights-refused-without-session", "enter-config", set }, set + ", shown");

        controller.SetMode(mode);
        expect_sent(device, 4, { "enter-config-again", set }, set + ", shown again");

        controller.SaveMode(mode);
        expect_sent(device, 6, { "enter-config-again", set, "save", "leave-config" }, set + ", saved");
    }

    // The first paint asks whether the mouse is painting, enters paint mode, asks for paint
    // commands to show at once, and paints. After that a paint is one report.
    {
        hid_device                  device;
        DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");

        controller.PaintFill(0xFF, 0xFF, 0xFF);
        expect_sent(device, 1, { "paint-no-lights-refused-without-session", "enter-paint", "paint-show-at-once", "paint-fill-white" }, "the first fill");

        controller.PaintFill(0x00, 0x00, 0xFF);
        controller.PaintFill(0x00, 0xFF, 0x00);
        controller.PaintFill(0x00, 0x00, 0x00);
        expect_sent(device, 5, { "paint-fill-blue", "paint-fill-green", "paint-fill-black" }, "later fills");

        // Lights one at a time, at every position the capture painted, and two in one report.
        size_t before = device.sent.size();
        std::vector<std::string> names;

        for(unsigned char position = 0; position < 24; position++)
        {
            bool                        blue    = position < 22;
            ducky_secret_m_retro_light  light   = { position, (unsigned char)(blue ? 0x00 : 0xFF), (unsigned char)(blue ? 0x00 : 0xFF), 0xFF };
            char                        name[32];

            snprintf(name, sizeof(name), "paint-light-%02d-%s", position, blue ? "blue" : "white");
            names.push_back(name);
            controller.PaintLights(&light, 1);
        }

        const ducky_secret_m_retro_light two[2] = { { 0, 0x00, 0x00, 0xFF }, { 1, 0x00, 0xFF, 0x00 } };
        controller.PaintLights(two, 2);
        names.push_back("paint-two-lights");

        expect_sent(device, before, names, "painting lights");

        // Going back to one of the mouse's own modes leaves paint mode first.
        before = device.sent.size();
        controller.SetMode(DUCKY_SECRET_M_RETRO_MODE_STATIC);
        expect_sent(device, before, { "leave-paint", "enter-config", "set-mode-static" }, "a mode after painting");

        // And from the config session that leaves open, paint mode is entered directly.
        before = device.sent.size();
        controller.PaintFill(0xFF, 0xFF, 0xFF);
        expect_sent(device, before, { "enter-paint-from-config", "paint-show-at-once", "paint-fill-white" }, "painting after a mode");
    }

    // A mouse that an earlier program left in paint mode is not blanked by entering it again.
    {
        hid_device device;
        device.state = "paint";

        DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");

        controller.PaintFill(0x00, 0x00, 0xFF);
        expect_sent(device, 1, { "paint-no-lights", "paint-show-at-once", "paint-fill-blue" }, "painting a mouse found in paint mode");
    }

    // Nor is it sent a config session over its paint mode.
    {
        hid_device device;
        device.state = "paint";

        DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");

        controller.SetMode(DUCKY_SECRET_M_RETRO_MODE_OFF);
        expect_sent(device, 1, { "paint-no-lights", "leave-paint", "enter-config", "set-mode-off" }, "a mode for a mouse found in paint mode");
    }

    // Something else ends paint mode behind the driver's back: the refused paint command is
    // sent again once paint mode is back.
    {
        hid_device                  device;
        DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");

        controller.PaintFill(0xFF, 0xFF, 0xFF);
        device.state = "idle";

        size_t before = device.sent.size();
        controller.PaintLights(nullptr, 0);
        expect_sent(device, before, { "paint-no-lights-refused-without-session", "paint-no-lights-refused-without-session", "enter-paint", "paint-show-at-once", "paint-no-lights" }, "painting after paint mode was ended elsewhere");
    }

    // A device that does not answer the version query is sent nothing else.
    {
        hid_device device;
        device.answers = false;

        DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");
        unsigned char               mode = 0xEE;

        expect(!controller.IsSupported(), "a device that does not answer is not supported");
        controller.SetMode(DUCKY_SECRET_M_RETRO_MODE_STATIC);
        controller.SaveMode(DUCKY_SECRET_M_RETRO_MODE_STATIC);
        controller.PaintFill(0xFF, 0xFF, 0xFF);
        expect(!controller.ReadMode(&mode), "no mode is read from a device that does not answer");
        expect(device.sent.size() == 1, "nothing but the version query goes to a device that does not answer, got " + std::to_string(device.sent.size()) + " reports");
    }

    // The mouse refuses mode values past the five it has, so they are not sent.
    {
        hid_device                  device;
        DuckySecretMRetroController controller(&device, "fake", "Ducky Secret M Retro");

        controller.SetMode(DUCKY_SECRET_M_RETRO_MODE_COUNT);
        controller.SaveMode(DUCKY_SECRET_M_RETRO_MODE_COUNT);
        expect(device.sent.size() == 1, "a mode the mouse does not have sends nothing");
    }

    if(failures > 0)
    {
        printf("%d checks failed\n", failures);
        return 1;
    }

    printf("ok: the driver's reports for 5 modes, 4 fills and 25 light reports are ones the mouse took, in the states the capture has them\n");
    return 0;
}
