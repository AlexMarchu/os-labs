#include "channel.h"
#include <iostream>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <chrono>
#include <thread>

// Параметры по умолчанию
namespace {
const char*  kPipeName    = "temp_sim";
const int    kIntervalMs  = 1000;   // 1 измерение в секунду
const double kBaseTemp    = 22.0;   // средняя температура
const double kAmplitude   = 3.0;    // ±3 градуса
const double kNoise       = 0.1;    // шум ±0.1
}

// Псевдо-случайный шум: чтобы не тянуть <random> и seed-контроль.
static double noise() {
    return (std::rand() % 200 - 100) / 1000.0;   // [-0.1, 0.1]
}

static double current_temp(long long tick) {
    // Синусоида с периодом 60 секунд + шум
    double t = static_cast<double>(tick) / 60.0;
    return kBaseTemp + kAmplitude * std::sin(2.0 * M_PI * t) + noise();
}

int main(int argc, char** argv) {
    int interval_ms = kIntervalMs;
    long long max_ticks = -1;   // -1 = бесконечно

    // Простые CLI-флаги
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--interval-ms" && i + 1 < argc) {
            interval_ms = std::atoi(argv[++i]);
        } else if (a == "--ticks" && i + 1 < argc) {
            max_ticks = std::atoll(argv[++i]);
        } else if (a == "--pipe" && i + 1 < argc) {
            // (для будущего)
        }
    }

    std::cout << "simulator: connecting to pipe '" << kPipeName << "'...\n";
    if (!channel::open_writer(kPipeName)) {
        std::cerr << "simulator: failed to open pipe\n";
        return 1;
    }
    std::cout << "simulator: connected, interval=" << interval_ms << " ms\n";

    std::srand(static_cast<unsigned>(std::time(nullptr)));

    for (long long tick = 0; max_ticks < 0 || tick < max_ticks; ++tick) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "TEMP %.2f", current_temp(tick));

        if (!channel::write_line(buf)) {
            std::cerr << "simulator: write failed, exiting\n";
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
    }

    std::cout << "simulator: done\n";
    channel::close();
    return 0;
}