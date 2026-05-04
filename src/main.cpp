// src/main.cpp
#include "matching/MatchingEngine.h"
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

using namespace trading;

static Side parseSide(const std::string& s) {
    return (s == "BUY") ? Side::BUY : Side::SELL;
}

static void producerLoop(MatchingEngine& engine) {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string token;
        ss >> token;

        Command cmd;

        if (token == "NEW") {
            std::string id, sideStr;
            int32_t qty; double price;
            if (!(ss >> id >> sideStr >> qty >> price)) {
                std::cerr << "[WARN] NEW: expected: NEW <id> <BUY|SELL> <qty> <price>\n";
                continue;
            }
            cmd = {CommandType::NEW, id, parseSide(sideStr), toTicks(price), qty};
        } else if (token == "CANCEL") {
            std::string id;
            if (!(ss >> id)) { std::cerr << "[WARN] CANCEL: missing id\n"; continue; }
            cmd = {CommandType::CANCEL, id};
        } else if (token == "MODIFY") {
            std::string id; int32_t qty; double price;
            if (!(ss >> id >> qty >> price)) {
                std::cerr << "[WARN] MODIFY: expected: MODIFY <id> <qty> <price>\n";
                continue;
            }
            cmd = {CommandType::MODIFY, id, Side::BUY, toTicks(price), qty};
        } else if (token == "FILL") {
            std::string sideStr; int32_t qty; double price;
            if (!(ss >> sideStr >> qty >> price)) {
                std::cerr << "[WARN] FILL: expected: FILL <BUY|SELL> <qty> <price>\n";
                continue;
            }
            cmd = {CommandType::FILL, "", parseSide(sideStr), toTicks(price), qty};
        } else if (token == "PRICE") {
            double price;
            if (!(ss >> price)) { std::cerr << "[WARN] PRICE: missing value\n"; continue; }
            cmd = {CommandType::PRICE, "", Side::BUY, toTicks(price), 0};
        } else if (token == "PRINT") {
            cmd = {CommandType::PRINT, "", Side::BUY, 0, 0};
        } else if (token == "EXIT" || token == "QUIT") {
            break;
        } else {
            std::cerr << "[WARN] Unknown command: " << token << "\n";
            continue;
        }

        engine.submit(std::move(cmd));
    }
    engine.stop();
}

int main() {
    MatchingEngine engine;
    engine.start();

    std::cout << "Trading Engine ready.\n"
              << "Commands: NEW <id> <BUY|SELL> <qty> <price>\n"
              << "          CANCEL <id>\n"
              << "          MODIFY <id> <qty> <price>\n"
              << "          FILL <BUY|SELL> <qty> <price>\n"
              << "          PRICE <price>\n"
              << "          PRINT\n"
              << "          EXIT\n";

    producerLoop(engine);
    return 0;
}
