#pragma once

#include <SoftwareSerial.h>

// Both protocols use this transport. Keep UART setup out of the protocol drivers.
// Use UART0 RX only: GPIO15 is reserved for wakeup. TX stays on GPIO12.
class BmsSerial
{
public:
#ifdef BMS_HAS_HW_UART_RX
    static constexpr bool supportsHardwareRx = true;
#else
    static constexpr bool supportsHardwareRx = false;
#endif

    // Opt-in from the settings, set it before begin(). While UART0 is in use there is no debug output on USB.
    inline static bool useHardwareRx = false;

    Stream &begin(int rx, int tx)
    {
        if (!supportsHardwareRx || !useHardwareRx || rx != 13)
        {
            serial.begin(9600, SWSERIAL_8N1, rx, tx, false);
            return serial;
        }
        if (!hardwareRx)
            usbBaud = Serial.baudRate();
        hardwareRx = true;
        Serial.println(F("BMS data is received by the hardware UART, no more debug output on USB"));
        Serial.flush();
        Serial.end();
        Serial.setRxBufferSize(256);
        Serial.begin(9600, SERIAL_8N1, SERIAL_RX_ONLY); // no TX, after the swap it would be GPIO15
        Serial.swap();                                  // RX GPIO3 -> GPIO13
        serial.begin(9600, SWSERIAL_8N1, -1, tx, false); // send only
        return split;
    }

    void end()
    {
        serial.end();
        if (!hardwareRx)
            return;
        hardwareRx = false;
        Serial.end(); // releases GPIO13
        Serial.begin(usbBaud); // debug output on USB again
    }

private:
    // Receives with UART0, sends with SoftwareSerial
    class SplitStream : public Stream
    {
    public:
        explicit SplitStream(SoftwareSerial &tx) : tx(tx) {}

        int available() override { return Serial.available(); }
        int read() override { return Serial.read(); }
        int peek() override { return Serial.peek(); }
        size_t readBytes(char *buffer, size_t length) override
        {
            Serial.setTimeout(_timeout);
            return Serial.readBytes(buffer, length);
        }
        size_t readBytes(uint8_t *buffer, size_t length) override { return readBytes((char *)buffer, length); }

        size_t write(uint8_t data) override { return tx.write(data); }
        size_t write(const uint8_t *buffer, size_t length) override { return tx.write(buffer, length); }
        using Print::write;

        // Drop everything received so far, like SoftwareSerial::flush()
        void flush() override
        {
            while (Serial.available() > 0)
                Serial.read();
        }

    private:
        SoftwareSerial &tx;
    };

    SoftwareSerial serial;
    SplitStream split{serial};
    bool hardwareRx = false;
    unsigned long usbBaud = 115200;
};
