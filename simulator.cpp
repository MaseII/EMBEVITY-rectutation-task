#include <iostream>
#include <vector>
#include <map>
#include <cstring>
#include <cmath>
#include <thread>
#include <chrono>
#include <fstream>
#include <sstream>
#include <io.h>


#include "common.h"

class BM1390Simulator {
public:
    std::map<uint8_t, uint8_t> registers;
    bool running;


// Funkcja pomocnicza do parsowania

    std::string getValueByKey(const std::string& line, const std::string& key) {
        size_t pos = line.find(key);
        if (pos != std::string::npos) {
            size_t start = pos + key.length();
            // Pomiń spacje
            while (start < line.length() && std::isspace(line[start])) start++;
            // Znajdź koniec liczby
            size_t end = start;
            while (end < line.length() && (isdigit(line[end]) || line[end] == '.' || line[end] == '-')) end++;
            return line.substr(start, end - start);
        }
        return "";
    }

    void updatePhysics() {
        std::ifstream file("222.txt");
        
        if (!file.is_open()) {
            std::cerr << "[SIM] Error: Could not open 222.txt" << std::endl;
            return; 
        }

        std::string line;
        std::cout << "[SIM] Starting simulation" << std::endl;

        while (running) {
            if (std::getline(file, line)) {
                if (line.empty()) continue;

                
                std::stringstream ss(line);
                std::string temp, dateStr, timeStr;
                ss >> temp >> temp >> dateStr >> timeStr; 

                // parsowanie daty
                int year = 1, month = 1, day = 1;
                size_t Dash1 = dateStr.find('-');
    
                year = std::stoi(dateStr.substr(Dash1 - 2, 2));
                month = std::stoi(dateStr.substr(Dash1 + 1, 2));
                day = std::stoi(dateStr.substr(Dash1 + 4, 2));
                
                // parsowanie czasu
                int hour = 0, minute = 0, second = 0, millisecond = 0;
                size_t Colon1 = timeStr.find(':');
                size_t Colon2 = timeStr.find(':', Colon1 + 1);
                size_t DotTime = timeStr.find('.', Colon2 + 1);

                hour = std::stoi(timeStr.substr(0, 2));
                minute = std::stoi(timeStr.substr(Colon1 + 1, 2));
                second = std::stoi(timeStr.substr(Colon2 + 1, 2));
                millisecond = std::stoi(timeStr.substr(DotTime + 1, 3));
                            
                        
                    
                

                // Parsowanie Ciśnienia 
                std::string prsStr = getValueByKey(line, "PRS:");
                int pressurePa = 0;
                if (!prsStr.empty()) pressurePa = std::stoi(prsStr);

                // Parsowanie Temperatury

                std::string tmpStr = getValueByKey(line, "TMP:");
                size_t DotTemp = tmpStr.find('.');
                int tempC = 0;
                if (!tmpStr.empty()) tempC = std::stoi(tmpStr.substr(0,DotTemp)+tmpStr.substr(DotTemp+1,1));


                // aktualizacja rejestrów 
                
                // DATA/CZAS
                registers[BM1390_Regs::DATE_OUT_Y] = (uint8_t)year;
                registers[BM1390_Regs::DATE_OUT_M] = (uint8_t)month;
                registers[BM1390_Regs::DATE_OUT_D] = (uint8_t)day;
                registers[BM1390_Regs::TIME_OUT_H] = (uint8_t)hour;
                registers[BM1390_Regs::TIME_OUT_M] = (uint8_t)minute;
                registers[BM1390_Regs::TIME_OUT_S] = (uint8_t)second;
                registers[BM1390_Regs::TIME_OUT_MS] = (uint8_t)millisecond;
                

                // CIŚNIENIE
                registers[BM1390_Regs::PRESS_OUT_7_0]  = (pressurePa & 0xFF);         
                registers[BM1390_Regs::PRESS_OUT_15_8] = (pressurePa >> 8) & 0xFF;    
                registers[BM1390_Regs::PRESS_OUT_XL]   = (pressurePa >> 16) & 0xFF;   

                // TEMPERATURA
                registers[BM1390_Regs::TEMP_OUT_7_0]  = (tempC & 0xFF);
                registers[BM1390_Regs::TEMP_OUT_15_8] = (tempC >> 8) & 0xFF;

                // Logowanie debugowe
                printf("[SIM] Data Read -> Date: %d %d %d Time: %d:%d:%d.%03d | PRS: %d Pa (0x%06X) | TMP: %d C/10\n", 
                        year, month, day, hour, minute, second, millisecond, pressurePa, pressurePa, tempC);

            
            } else {
                // przewiń plik 
                file.clear(); 
                file.seekg(0);
                std::cout << "[SIM] End of file. Looping" << std::endl;
            }

        
        }
        file.close();
    }


    BM1390Simulator()  {
        running = true;
    }
    ~BM1390Simulator() {
        running = false;
    }

};
main(){
    BM1390Simulator sim;
    sim.updatePhysics();
    return 0;
}