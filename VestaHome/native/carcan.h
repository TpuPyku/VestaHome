// carcan.h - VestaHome: the car's sensors (vh_tasks.inc kCarSensor) the CAN module's state has (vcan3.h; the user
// 2026-12-08: "VT и виджет должны брать данные с кан, а недостающие, если есть, с ОБД"): the revs, the coolant, the
// speed, outside, the tank (litres), the range - the module's first, the OBD adapter's when it has them not. Pure.
#ifndef VESTA_CARCAN_H
#define VESTA_CARCAN_H

struct VCan3;

enum { CARCAN_RPM = 6, CARCAN_COOL = 7, CARCAN_KMH = 9, CARCAN_AIR = 20, CARCAN_FUEL = 21, CARCAN_RANGE = 26 };

// The sensor id's value from c as text with its unit into v ("812 об/мин", "26,5 л"; cut to n); false - not one of
// the module's sensors, or c has it not
bool CarCanText(int id, const VCan3* c, wchar_t* v, int n);

#endif
