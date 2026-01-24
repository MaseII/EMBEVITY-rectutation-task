#include <iostream>
#include <vector>
#include <stdexcept>
#include <cmath>
#include <string>
#include <chrono>
#include <thread>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

#include "common.h"

// =============================================================
// Emulacja I2C
// =============================================================
class I2CDriver {
private:
    SOCKET sock;
    struct sockaddr_in serv_addr;
    bool connected;
    uint8_t end = (uint8_t)I2CTiming::P;
public:
    
    I2CDriver() : sock(INVALID_SOCKET), connected(false) {
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            throw std::runtime_error("WSAStartup failed");
        }
    }

    ~I2CDriver() {
        if (connected) closesocket(sock);
        WSACleanup();
    }

    bool connectToSimulator(const std::string& ip = "127.0.0.1") {
        if ((sock = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET) return false;

        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(SIM_PORT);
        inet_pton(AF_INET, ip.c_str(), &serv_addr.sin_addr);

        if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) return false;
        
        connected = true;
        return true;
    }
    //typowy ciag koment (naglowek) z datashetu
    bool beginComs(I2CCommand command){
        uint8_t status;
        I2CRequestHeader header = { (uint8_t)I2CTiming::S ,(uint8_t)I2CSlaveadress::BM1390,(uint8_t)command };
        if (send(sock, (const char*)&header, sizeof(header), 0) == SOCKET_ERROR) return false;
        if (recv(sock, (char*)&status, 1, 0) <= 0 || status != (uint8_t)I2CStatus::ACK) return false;
        return true;
    }
    // wskazania rejestru
    bool indicateReg(uint8_t regAddr){
        uint8_t status;
        if (beginComs(I2CCommand::WRITE) != true) return false;
        if (send(sock, (const char*)&regAddr, sizeof(regAddr), 0) == SOCKET_ERROR) return false;
        if (recv(sock, (char*)&status, 1, 0) <= 0 || status != (uint8_t)I2CStatus::ACK) return false;
        return true;
    }
    // komenda stop jako naglowek nie udalo mi sie zaimplementowac jej jako pojedynczego sygnalu
    // bez robienia sterownika typowo pod jeden zapis i jeden odczyt
    bool sendStop() {
        I2CRequestHeader header = { (uint8_t)I2CTiming::P, 0, 0 }; 
        if (send(sock, (const char*)&header, sizeof(header), 0) == SOCKET_ERROR) return false;
        return true;
    }

    bool readBytes(uint8_t regAddr, uint8_t length, std::vector<uint8_t>& buffer) {
        if (!connected) return false;
        if (indicateReg(regAddr) != true) return false;
        if (beginComs(I2CCommand::READ) != true) return false;

        // Odbierz Dane
        buffer.resize(length);
        uint8_t status = (uint8_t)I2CStatus::ACK;
        int totalRead = 0;
         while (totalRead < length){
            int bytes = recv(sock, (char*)buffer.data() + totalRead, 1, 0);
            if (bytes <= 0) return false;
            totalRead += bytes;
            if(totalRead < length)
            send(sock, (const char*)&status, 1, 0);
        }
        status = (uint8_t)I2CStatus::NACK;
        if (send(sock, (const char*)&status, 1, 0) == SOCKET_ERROR) return false;
        sendStop();
        return true;
    }

    bool writeByte(uint8_t regAddr, uint8_t val) {
        if (!connected) return false;
        if (indicateReg(regAddr) != true) return false;
        if (beginComs(I2CCommand::WRITE) != true) return false;

        if (send(sock, (const char*)&val, 1, 0) == SOCKET_ERROR) return false;
        uint8_t status;
        if (recv(sock, (char*)&status, 1, 0) <= 0) return false;
        sendStop();
        return status == (uint8_t)I2CStatus::ACK;
    }
};

// =============================================================
// STEROWNIK (BM1390GLV-ZTR Driver)
// =============================================================
class BM1390Device {
private:
    I2CDriver& i2c;

public:
    BM1390Device(I2CDriver& driver) : i2c(driver) {}

    bool init() {
        std::vector<uint8_t> id(1);
        
        if (!i2c.readBytes(BM1390_Regs::PART_ID, 1, id)) return false;
        
        if (id[0] != BM1390_Regs::WIA_VAL) {
            std::cerr << "[DRV] ID Mismatch: 0x" << std::hex << (int)id[0] << std::dec << std::endl;
            return false;
        }
        return i2c.writeByte(BM1390_Regs::MODE_CTRL, 0x01);
    }

    uint32_t getData(const uint8_t Reg, int size) {
        std::vector<uint8_t> raw(size);
        uint32_t data = 0x00000000;
        int i;
        // Odczyt burst od adresu 0x1A
        if (i2c.readBytes(Reg, size, raw)) {
            for( i = 0; i < size; i++){
                data = data | (raw[size - i-1] << 8*i);
            }
            return data;
        }
        return  0 ; 
    }
    void getNewData(){
        i2c.writeByte(BM1390_Regs::MODE_CTRL, 0x01);
    }
};


// =============================================================
// MAIN
// =============================================================


int main(int argc, char* argv[]) {
  


    I2CDriver driver;
    std::cout << "[APP] Connecting to simulator..." << std::endl;
    
    while (!driver.connectToSimulator()) {
        std::cout << "[APP] Waiting for simulator..." << std::endl;
        Sleep(1000);
    }

    // 3. Inicjalizacja Sterownika
    BM1390Device sensor(driver);
    if (!sensor.init()) {
        std::cerr << "[APP] Sensor initialization failed!" << std::endl;
        return -1;
    }
    std::cout << "[APP] Sensor initialized." << std::endl;

   

    while (true) {
        uint32_t prs = sensor.getData(BM1390_Regs::PRESS_OUT_15_8, 3);
        uint32_t tmp = sensor.getData(BM1390_Regs::TEMP_OUT_15_8, 2);
        uint32_t date = sensor.getData(BM1390_Regs::DATE_OUT_Y, 3);
        uint32_t time = sensor.getData(BM1390_Regs::TIME_OUT_H, 3);
        uint32_t msec = sensor.getData(BM1390_Regs::TIME_OUT_MS_15_8, 2);
        sensor.getNewData();
        printf("[APP] prs->%08X tmp->%08X date->%08X time->%08X msec->%08X\n",prs,tmp,date,time,msec);
        Sleep(100); 
        
    }

    return 0;
}