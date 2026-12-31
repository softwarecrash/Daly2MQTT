#pragma once

#include "daly.h"
#include <DalySerial.h>

// Both drivers share the same pins. Only the selected UART may own the RX interrupt.
class DalyAuto
{
    enum class Mode { Idle, ProbePrimary, ProbeFallback, Retry, Primary, Fallback };
    Mode mode = Mode::Idle;
    DalySerial primary;
    DalyBms fallback;
    unsigned long since = 0;
    unsigned long waitMs = 0;
    unsigned int tries = 0;
    std::function<void()> publish;

    void schedule(Mode next, unsigned long delayMs)
    {
        mode = next;
        since = millis();
        waitMs = delayMs;
    }

    void startDetection()
    {
        tries = 0;
        primary.Init();
        schedule(Mode::ProbePrimary, 150);
    }

public:
    // The application sees only complete snapshots, never partial probe data.
    DalyMeasurements get{};
    String failCodeArr;

    DalyAuto(int rx, int tx) : primary(rx, tx), fallback(rx, tx) {}

    static bool isDriverLog(const char *format)
    {
        return strncmp(format, "<BMS >", 6) == 0 || strncmp(format, "<BMSS>", 6) == 0 ||
               strncmp(format, "<DalySerial>", 12) == 0;
    }

    void Init()
    {
        get.chargeDischargeStatus = "Offline";
        primary.callback([this]() {
            get = primary.get;
            failCodeArr = primary.failCodeArr;
            if (publish) publish();
        });
        fallback.callback([this]() {
            get = fallback.get;
            failCodeArr = fallback.failCodeArr;
            if (publish) publish();
        });
        startDetection();
    }

    void callback(std::function<void()> func) { publish = func; }
    bool getState() const { return get.connectionState; }

    void loop()
    {
        if (mode == Mode::Primary) { primary.loop(); return; }
        if (mode == Mode::Fallback) { fallback.loop(); return; }
        if (millis() - since < waitMs) return;

        switch (mode)
        {
        case Mode::ProbePrimary:
            if (primary.getPackMeasurements())
            {
                mode = Mode::Primary;
                primary.previousTime = millis();
            }
            else if (++tries < 2)
                schedule(Mode::ProbePrimary, 150);
            else
            {
                primary.end();
                fallback.Init();
                schedule(Mode::ProbeFallback, 150);
            }
            break;
        case Mode::ProbeFallback:
            if (fallback.getPackMeasurements(1))
            {
                mode = Mode::Fallback;
                fallback.previousTime = millis();
            }
            else
            {
                fallback.end();
                schedule(Mode::Retry, 3000);
                if (publish) publish();
            }
            break;
        case Mode::Retry:
            startDetection();
            break;
        default:
            break;
        }
    }

    bool setChargeMOS(bool value)
    {
        return mode == Mode::Primary ? primary.setChargeMOS(value) :
               mode == Mode::Fallback && fallback.setChargeMOS(value);
    }
    bool setDischargeMOS(bool value)
    {
        return mode == Mode::Primary ? primary.setDischargeMOS(value) :
               mode == Mode::Fallback && fallback.setDischargeMOS(value);
    }
    bool setSOC(float value)
    {
        return mode == Mode::Primary ? primary.setSOC(value) :
               mode == Mode::Fallback && fallback.setSOC(value);
    }
    bool setBmsReset()
    {
        return mode == Mode::Primary ? primary.setBmsReset() :
               mode == Mode::Fallback && fallback.setBmsReset();
    }
};
