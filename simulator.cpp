#include <iostream>
#include <vector>
#include <map>
#include <cstring>
#include <cmath>
#include <thread>
#include <chrono>
#include <fstream>
#include <sstream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <io.h>

#pragma comment(lib, "ws2_32.lib")

#include "common.h"

class BM1390Simulator {
private:
    std::map<uint8_t, uint8_t> registers;
    SOCKET server_fd, new_socket; 
    std::ifstream file;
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
        
        if (!file.is_open()) {
            std::cerr << "[SIM] Error: Could not open 222.txt" << std::endl;
            return; 
        }
        
        std::string line;

       
        std::cout << "[SIM] Starting simulation" << std::endl;  // linia pokazująca, ze program działa i prowadzi symylacje jest tu na wypadek zawieszenia sie symulatora

        
            if (std::getline(file, line)) {
                
                std::stringstream ss(line);
                std::string temp, dateStr, timeStr;
                ss >> temp >> temp >> dateStr >> timeStr; 

                // parsowanie daty
                int year = 1, month = 1, day = 1;
                size_t Dash1 = dateStr.find('-');
                if (Dash1 != std::string::npos) {
                    year = std::stoi(dateStr.substr(Dash1 - 2, 2));
                    month = std::stoi(dateStr.substr(Dash1 + 1, 2));
                    day = std::stoi(dateStr.substr(Dash1 + 4, 2));
                }

                // parsowanie czasu
                int hour = 0, minute = 0, second = 0, millisecond = 0;
                size_t Colon1 = timeStr.find(':');
                size_t Colon2 = timeStr.find(':', Colon1 + 1);
                size_t DotTime = timeStr.find('.', Colon2 + 1);
                
                if (Colon1 != std::string::npos) {
                    hour = std::stoi(timeStr.substr(0, 2));
                    if (Colon2 != std::string::npos) {
                        minute = std::stoi(timeStr.substr(Colon1 + 1, 2));
                        if (DotTime != std::string::npos) {
                            second = std::stoi(timeStr.substr(Colon2 + 1, 2));
                            millisecond = std::stoi(timeStr.substr(DotTime + 1, 3));
                            
                        }
                    }
                }

                //Parsowanie Ciśnienia
                std::string prsStr = getValueByKey(line, "PRS:");
                uint32_t pressurePa = 0;
                if (!prsStr.empty()) pressurePa = std::stoi(prsStr);

                // Parsowanie Temperatury 
                std::string tmpStr = getValueByKey(line, "TMP:");
                size_t DotTemp = tmpStr.find('.');
                int tempC = 0;
                if (!tmpStr.empty()) tempC = std::stoi(tmpStr.substr(0,DotTemp)+tmpStr.substr(DotTemp+1,1));


                //aktualizacja rejestrów 
                
                // DATA/CZAS
                registers[BM1390_Regs::DATE_OUT_Y] = (uint8_t)year;
                registers[BM1390_Regs::DATE_OUT_M] = (uint8_t)month;
                registers[BM1390_Regs::DATE_OUT_D] = (uint8_t)day;
                registers[BM1390_Regs::TIME_OUT_H] = (uint8_t)hour;
                registers[BM1390_Regs::TIME_OUT_M] = (uint8_t)minute;
                registers[BM1390_Regs::TIME_OUT_S] = (uint8_t)second;
                registers[BM1390_Regs::TIME_OUT_MS_15_8] = (uint8_t)(millisecond >> 8) & 0xFF;
                registers[BM1390_Regs::TIME_OUT_MS_7_0] = (uint8_t)millisecond & 0xFF;

                // CIŚNIENIE

                registers[BM1390_Regs::PRESS_OUT_XL]  = pressurePa & 0xFF;         
                registers[BM1390_Regs::PRESS_OUT_7_0] = (pressurePa >> 8) & 0xFF;    
                registers[BM1390_Regs::PRESS_OUT_15_8]   = (pressurePa >> 16) & 0xFF;   
               
                //TEMPERATURA
                registers[BM1390_Regs::TEMP_OUT_7_0]  = (tempC & 0xFF);
                registers[BM1390_Regs::TEMP_OUT_15_8] = (tempC >> 8) & 0xFF;

                // debug
                //printf("[SIM] PRESS_OUT_15_8 %02X, PRESS_OUT_7_0 %02X, PRESS_OUT_XL %02X\n", 
                        //registers[BM1390_Regs::PRESS_OUT_15_8],registers[BM1390_Regs::PRESS_OUT_7_0],registers[BM1390_Regs::PRESS_OUT_XL]);
               
                //printf("[SIM] File Update -> Date: %d %d %d Time: %d:%d:%d.%03d | PRS: %d Pa (0x%06X) | TMP: %d C/10\n", 
                        //year, month, day, hour, minute, second, millisecond, pressurePa, pressurePa, tempC);

            
            } else {
                // przewiń plik
                file.clear(); 
                file.seekg(0);
                std::cout << "[SIM] End of file. Looping..." << std::endl;
            }
            registers[BM1390_Regs::MODE_CTRL] = 0x00;
        
        
       
    }

public:
    BM1390Simulator() : running(true), server_fd(INVALID_SOCKET), new_socket(INVALID_SOCKET) {
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
        file.open("222.txt");
        
        registers[BM1390_Regs::PART_ID] = BM1390_Regs::WIA_VAL; 
        registers[BM1390_Regs::MODE_CTRL] = 0x00;
    }

    ~BM1390Simulator() {
        running = false;
        if (file.is_open()) {
            file.close();
        }
        if (server_fd != INVALID_SOCKET) closesocket(server_fd);
        WSACleanup();
    }

    void startServer() {

        struct sockaddr_in address;
        int addrlen = sizeof(address);

        // Tworzenie gniazda
        if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET) {
            std::cerr << "Socket failed with error: " << std::endl;
            WSACleanup();
            exit(EXIT_FAILURE);
        }

        char opt = 1;
        if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
            std::cerr << "Setsockopt failed: " << std::endl;
            closesocket(server_fd);
            WSACleanup();
            exit(EXIT_FAILURE);
        }

        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(SIM_PORT);

        // Bindowanie
        if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR) {
            std::cerr << "Bind failed: " <<  std::endl;
            closesocket(server_fd);
            WSACleanup();
            exit(EXIT_FAILURE);
        }

        // Nasłuchiwanie
        if (listen(server_fd, 3) == SOCKET_ERROR) {
            std::cerr << "Listen failed: " << std::endl;
            exit(EXIT_FAILURE);
        }

        std::cout << "[SIM] BM1390 Simulator (Windows) listening on port " << SIM_PORT << "..." << std::endl;

        while (running) {
            // Akceptowanie połączenia
            new_socket = accept(server_fd, (struct sockaddr *)&address, &addrlen);
            if (new_socket == INVALID_SOCKET) {
                std::cerr << "Accept failed: " << std::endl;
                continue; 
            }
            
            std::cout << "[SIM] Driver connected." << std::endl;
            handleClient(new_socket);
        }
    }

    void handleClient(SOCKET sock) {
        I2CRequestHeader header;
        int valread;
        uint8_t reg_adr = 0x00;
        uint8_t rec_data = 0x00;
        uint8_t status = (uint8_t)I2CStatus::ACK;
        
        while ((valread = recv(sock, (char*)&header, sizeof(header), 0)) > 0) {
            // Obsługa P
            if (header.timing == (uint8_t)I2CTiming::P) {
                reg_adr = 0x00;
                if(registers[BM1390_Regs::MODE_CTRL] == 0x01) updatePhysics();
                continue;
            }
            // Obsługa S
            if (header.timing == (uint8_t)I2CTiming::S && header.slave_addr == (uint8_t)I2CSlaveadress::BM1390) {
                send(sock, (const char*)&status, 1, 0);
                // WRITE
                if (header.command == (uint8_t)I2CCommand::WRITE) {
                    if (recv(sock, (char*)&rec_data, 1, 0) > 0) {
                        if (reg_adr == 0x00) {
                            reg_adr = rec_data;
                        } else {
                            registers[reg_adr] = rec_data;
                            
                        }
                        send(sock, (const char*)&status, 1, 0); 
                    }
                } //READ
                else if (header.command == (uint8_t)I2CCommand::READ) {
                    uint8_t clientStatus;
                    do {
                        send(sock, (const char*)&registers[reg_adr], 1, 0);
                        reg_adr++;
                        if (recv(sock, (char*)&clientStatus, 1, 0) <= 0) break;
                    } while (clientStatus == (uint8_t)I2CStatus::ACK);
                    
                }
            }
        }
        closesocket(sock);
        std::cout << "[SIM] Driver disconnected." << std::endl;
    }    
};

int main() {
    BM1390Simulator sim;
    sim.startServer();
    return 0;
}