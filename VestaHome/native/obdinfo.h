// obdinfo.h - VestaHome: the OBD adapter's values (ObdInfo) and states - the lowest layer: the driver (obd.h)
// fills it through the answers' parser (obdtake.h), the screens read it (deslop 2026-12-11: was in obd.h, so the
// parser and the driver knew each other).
#ifndef VESTA_OBDINFO_H
#define VESTA_OBDINFO_H

enum { OBD_IDLE, OBD_CONNECTING, OBD_ON, OBD_FAILED };
enum { kObdLines = 5, kObdDtcMax = 16 };
// the trouble codes (ObdReadDtc / ObdClearDtc): asked, being read, read (dtcN of them), being cleared, failed
enum { OBD_DTC_NONE, OBD_DTC_READING, OBD_DTC_READ, OBD_DTC_CLEARING, OBD_DTC_FAILED };

struct ObdInfo {
    int     state;                    // OBD_*
    wchar_t lines[kObdLines][96];     // the last steps, oldest first
    int     rpm, speed, coolant;      // -1 = no answer (yet)
    int     load, throttle;           // %: the engine's load (0104), the throttle (0111)
    int     intake, ambient;          // °C: the intake air (010F), outside (0146); -1000 = no answer
    int     fuel;                     // %: the tank (012F)
    int     maf100;                   // the air flow, g/s x 100 (0110): the fuel burnt
    int     mil, dtcs;                // "Check engine" on 1 / off 0, the trouble codes stored (0101)
    wchar_t volt[12];                 // ATRV: the adapter's supply voltage, "" none
    int     dtcState, dtcN;           // OBD_DTC_*; the codes read (03)
    char    dtc[kObdDtcMax][6];       // "P0133"
    int     monId;                    // listening to this CAN ID (ObdMonStart), -1 polling
    unsigned long monFrames, monFulls;  // its frames, its "BUFFER FULL" / "STOPPED"
    char    monLast[40];              // its last frame: "5D7 12 34 56 78 9A BC DE F0"
};

#endif
