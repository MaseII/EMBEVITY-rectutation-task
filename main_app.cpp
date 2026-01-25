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
        // założyłem konieczność pisania tylko do jednego rejestru naraz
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
        // Odczyt danych z paru rejestrów naraz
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
// algorytm wykrywania przejścia przez piętro
// =============================================================
class FloorDetector {
private:
    float referencePrs; 
    float referenceTmp;   
    float thresholdHight;        
    int thresholdTime;  
    float hight;
    float totalHight;      
    int32_t firstTime;
    int32_t secondTime;          
    

    enum class State { STABLE, DETECTING_UP, DETECTING_DOWN };
    State currentState;

public:
    FloorDetector(float thresholdH, int thresholdT) 
        : thresholdHight(thresholdH), 
          thresholdTime(thresholdT), 
          referencePrs(0.0f){}

    void setBaseline(uint32_t prs, uint32_t tmp) {
        referencePrs = prs;
        referenceTmp = tmp;
        currentState = State::STABLE;
        firstTime = 0;
        secondTime = 0;
        std::cout << "[ALG] Baseline set to: " << referencePrs << " Pa " << referenceTmp << " C/10" << std::endl;
    }

    void processSample(uint32_t currentPrs, uint32_t currentTmp, uint32_t currentTime, uint32_t currentMs) {
        if (referencePrs == 0.0f) {
            setBaseline(currentPrs, 7.0f);
            return;
        }

        //równanie na podstawie równania hypsometrycznego
        hight = 8.314*(referenceTmp + 2*2730 + currentTmp)/(0.0289*20*9.81)*log(referencePrs/currentPrs);

    
        
        if (hight > thresholdHight) { //mozliwe przejście w górę
            if (currentState == State::DETECTING_UP) {
                secondTime = (currentTime & 0xFF) * 1000 + ((currentTime>> 8) & 0xFF) * 60000 + ((currentTime>> 16) & 0xFF) * 3600000  + currentMs;
                //debug
                //printf("secondtimeUP:%d\n",secondTime);
            } else {
                currentState = State::DETECTING_UP;
                firstTime = (currentTime & 0xFF) * 1000 + ((currentTime>> 8) & 0xFF) * 60000 + ((currentTime>> 16) & 0xFF) * 3600000  + currentMs;
                //debug
                //printf("firsttimeUP:%d\n",firstTime);
            }
        } 
        else if (hight < -thresholdHight) { //mozliwe przejście w dół  
            if (currentState == State::DETECTING_DOWN) {
                secondTime = (currentTime & 0xFF) * 1000 + ((currentTime>> 8) & 0xFF) * 60000 + ((currentTime>> 16) & 0xFF) * 3600000  + currentMs;
                //debug
                //printf("secondtimeDOWN:%d\n",secondTime);
            } else {
                currentState = State::DETECTING_DOWN;
                firstTime = (currentTime & 0xFF) * 1000 + ((currentTime>> 8) & 0xFF) * 60000 + ((currentTime>> 16) & 0xFF) * 3600000  + currentMs;
                //debug
                //printf("firsttimeDOWN:%d\n",firstTime);
            }
        } 
        else {
            currentState = State::STABLE;
            firstTime = 0;
        }

        // sprawdzanie czsu na piętrze
        if (secondTime - firstTime >= thresholdTime) {
            if (currentState == State::DETECTING_UP) {
                notifyUser("FLOOR UP DETECTED");
                setBaseline(currentPrs, currentTmp);
            } else if (currentState == State::DETECTING_DOWN) {
                notifyUser("FLOOR DOWN DETECTED");
                setBaseline(currentPrs, currentTmp);
            }        
        }
    }

    void notifyUser(const std::string& msg) {
        totalHight = totalHight+hight;
        std::cout << "\n========================================\n";
        std::cout << "  NOTIFICATION: " << msg << "\n";
        std::cout << "  Hight: " << hight << " m\n";
        std::cout << "  Total Hight: " << totalHight  << " m\n";
        std::cout << "========================================\n" << std::endl;
    }
};

// =============================================================
// MAIN
// =============================================================
struct Config {
    float threshold = 0.2f;     //domyslnie zmiana wysokości o 20cm 
    int duration = 100;         //domyślnie czas pozostania na pietrze 100ms 
    int period = 100;           //domyslnie czas co który pobieramy nową próbkę 100ms
};
Config parseArguments(int argc, char* argv[]) {
    Config cfg;
    if (argc > 1) cfg.threshold = abs(std::stof(argv[1]));
    if (argc > 2) cfg.duration = std::stoi(argv[2]);
    if (argc > 3) cfg.period = std::stoi(argv[3]);
    return cfg;
}

int main(int argc, char* argv[]) {
    if (argc > 2 && std::stoi(argv[2])<= 0){
        std::cout << "[APP] duration must be greater than 0" << std::endl;
        return -1;
    }
    if (argc > 3 && std::stoi(argv[3])< 20){
        std::cout << "[APP] mesurment period must be grater or equal to 20" << std::endl;
        return -1;
    }
    Config cfg = parseArguments(argc, argv);
    std::cout << "[APP] Configuration -> Threshold: " << cfg.threshold 
              << " hPa, Duration: " << cfg.duration << " samples." << std::endl;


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

    // 4. Inicjalizacja Algorytmu
    FloorDetector detector(cfg.threshold, cfg.duration);

    while (true) {
        uint32_t prs = sensor.getData(BM1390_Regs::PRESS_OUT_15_8, 3);
        uint32_t tmp = sensor.getData(BM1390_Regs::TEMP_OUT_15_8, 2);
        //data okazała sie nie potrzebna ponieważ wszystkie pomiary w pliku zostaly wykonane jednego dnia 
        //algorytm jest wrażliwy na pomiary prowadzone na przełonie dat (pierwszy pomiar o np 23:59:59.998 drugi o 00:00:00.018)
        //uint32_t date = sensor.getData(BM1390_Regs::DATE_OUT_Y, 3);
        uint32_t time = sensor.getData(BM1390_Regs::TIME_OUT_H, 3);
        uint32_t msec = sensor.getData(BM1390_Regs::TIME_OUT_MS_15_8, 2);

        detector.processSample(prs,tmp,time,msec);
        sensor.getNewData();
        //debug
        //printf("[APP] prs->%08X tmp->%08X date->%08X time->%08X  time s->%08X time min->%08X time hour->%08X msec->%08X\n",prs,tmp,date,time,time & 0xFF,(time >> 8) & 0xFF,(time >> 16) & 0xFF,msec);
        Sleep(cfg.period); 
        
    }
    return 0;
}