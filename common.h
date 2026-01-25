#ifndef COMMON_H
#define COMMON_H

#include <cstdint>

// Port komunikacyjny
const int SIM_PORT = 8080;

// Typy operacji I2C
enum class I2CCommand : uint8_t {
    WRITE = 0x01,
    READ = 0x02
};

// Status odpowiedzi
enum class I2CStatus : uint8_t {
    ACK = 0x00,
    NACK = 0xF0
};

enum class I2CTiming : uint8_t {
    S = 0x01,
    P = 0XFF
};
enum class I2CSlaveadress : uint8_t {
    BM1390 = 0x5D,
};
// Wymuszamy wyrównanie do 1 bajtu dla struktur poniżej
#pragma pack(push, 1)

struct I2CRequestHeader {
    uint8_t timing;
    uint8_t slave_addr;
    uint8_t command;    
    
    //uint8_t length;     
};


#pragma pack(pop)

// Rejestry BM1390GLV-ZTR (z datasheetu oraz własne dodane w celu zasymulownaia odbierania czasu pomimo braku zegara wbudowanego w czujnik)
namespace BM1390_Regs {
    const uint8_t PART_ID = 0x10;       
    const uint8_t WIA_VAL = 0x34;   
    const uint8_t RESET = 0x10;
    const uint8_t MODE_CTRL = 0x12;
    
    // Dane ciśnienia 
    const uint8_t PRESS_OUT_XL = 0x1C;
    const uint8_t PRESS_OUT_15_8 = 0x1A;
    const uint8_t PRESS_OUT_7_0 = 0x1B;
    
    // Dane temperatury 
    const uint8_t TEMP_OUT_15_8 = 0x1D;
    const uint8_t TEMP_OUT_7_0 = 0x1E;
    // Dane czasu 
    const uint8_t TIME_OUT_H = 0x21;
    const uint8_t TIME_OUT_M = 0x22;
    const uint8_t TIME_OUT_S = 0x23;
    const uint8_t TIME_OUT_MS_15_8 = 0x24;
    const uint8_t TIME_OUT_MS_7_0 = 0x25;
    const uint8_t DATE_OUT_Y = 0x26;
    const uint8_t DATE_OUT_M = 0x27;
    const uint8_t DATE_OUT_D = 0x28;
}

#endif