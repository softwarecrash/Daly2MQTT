#pragma once

#include <SoftwareSerial.h>

// Both protocols use this transport. Keep UART setup out of the protocol drivers.
// On capable boards a future opt-in mode can return a split RX/TX Stream here.
// Use UART0 RX only: GPIO15 is reserved for wakeup. TX stays on GPIO12.
class BmsSerial
{
public:
#ifdef BMS_HAS_HW_UART_RX
    static constexpr bool supportsHardwareRx = true;
#else
    static constexpr bool supportsHardwareRx = false;
#endif

    Stream &begin(int rx, int tx)
    {
        serial.begin(9600, SWSERIAL_8N1, rx, tx, false);
        return serial;
    }

    void end() { serial.end(); }

private:
    SoftwareSerial serial;
};
