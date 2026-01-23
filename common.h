#ifndef COMMON_H
#define COMMON_H

#include <cstdint>

// Rejestry BM1390GLV-ZTR (z datasheetu oraz własne dodane w celu zasymulownaia odbierania czasu pomimo braku zegara wbudowanego w czujnik)
namespace BM1390_Regs {
    const uint8_t PART_ID = 0x10;       
    const uint8_t WIA_VAL = 0x34;   
    const uint8_t RESET = 0x10;
    const uint8_t MODE_CTRL = 0x12;
    
    // Dane ciśnienia 
    const uint8_t PRESS_OUT_XL = 0x1C;
    const uint8_t PRESS_OUT_15_8 = 0x1B;
    const uint8_t PRESS_OUT_7_0 = 0x1A;
    
    // Dane temperatury 
    const uint8_t TEMP_OUT_15_8 = 0x1D;
    const uint8_t TEMP_OUT_7_0 = 0x1E;
    // Dane czasu 
    const uint8_t TIME_OUT_H = 0x21;
    const uint8_t TIME_OUT_M = 0x22;
    const uint8_t TIME_OUT_S = 0x23;
    const uint8_t TIME_OUT_MS = 0x24;
    const uint8_t DATE_OUT_Y = 0x25;
    const uint8_t DATE_OUT_M = 0x26;
    const uint8_t DATE_OUT_D = 0x27;
}

#endif