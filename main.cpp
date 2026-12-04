#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include "channel.h"
#include "log.h"

int main(int argc, char** argv) {
    // --- параметры ---
    std::uint32_t hour_duration_ms    = 3600u * 1000u;
    std::uint32_t day_duration_ms     = 24u * 3600u * 1000u;
    std::uint32_t rotate_meas_ms      = 10u * 60u * 1000u;
    std::uint32_t rotate_hourly_ms    = 24u * 3600u * 1000u;
    std::uint32_t rotate_daily_ms     = 24u * 3600u * 1000u;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if      (a == "--hour-duration"   && i + 1 < argc) hour_duration_ms   = std::atoi(argv[++i]);
        else if (a == "--day-duration"    && i + 1 < argc) day_duration_ms    = std::atoi(argv[++i]);
        else if (a == "--rotate-meas"     && i + 1 < argc) rotate_meas_ms     = std::atoi(argv[++i]);
        else if (a == "--rotate-hourly"   && i + 1 < argc) rotate_hourly_ms   = std::atoi(argv[++i]);
        else if (a == "--rotate-daily"    && i + 1 < argc) rotate_daily_ms    = std::atoi(argv[++i]);
    }

    // --- канал ---
    std::cout << "temp_logger: waiting for pipe '" << channel::default_name() << "'...\n";
    if (!channel::open_reader(channel::default_name())) {
        std::cerr << "temp_logger: failed to open pipe\n";
        return 1;
    }
    std::cout << "temp_logger: connected\n";
    std::cout << "  hour-duration    = " << hour_duration_ms   << " ms\n";
    std::cout << "  day-duration     = " << day_duration_ms    << " ms\n";
    std::cout << "  rotate-meas      = " << rotate_meas_ms     << " ms\n";
    std::cout << "  rotate-hourly    = " << rotate_hourly_ms   << " ms\n";
    std::cout << "  rotate-daily     = " << rotate_daily_ms    << " ms\n";

    // --- логи ---
    MeasurementsLog meas;
    if (!meas.open("measurements.log")) {
        std::cerr << "failed to open measurements.log\n";
        return 1;
    }
    HourlyLog hourly;  hourly.open("hourly.log");
    DailyLog  daily;   daily.open("daily.log");

    // --- общие буферы ---
    AverageBuffer hourly_buf;
    AverageBuffer daily_buf;

    std::atomic<bool> quit{false};

    // --- поток-читатель ---
    std::thread reader([&]{
        std::string line;
        while (!quit.load() && channel::read_line(line)) {
            if (line.rfind("TEMP ", 0) != 0) continue;
            double t = 0.0;
            try { t = std::stod(line.substr(5)); }
            catch (...) { continue; }

            meas.append(t);
            hourly_buf.add(t);
            std::cout << "logged: " << line << "\n";
        }
        quit.store(true);
        std::cout << "reader: pipe closed\n";
    });

    // --- поток-таймеров ---
    std::uint64_t start_ms = channel::now_ms();
    std::uint64_t next_hour    = start_ms + hour_duration_ms;
    std::uint64_t next_day     = start_ms + day_duration_ms;
    std::uint64_t next_rot_m   = start_ms + rotate_meas_ms;
    std::uint64_t next_rot_h   = start_ms + rotate_hourly_ms;
    std::uint64_t next_rot_d   = start_ms + rotate_daily_ms;

    while (!quit.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::uint64_t now = channel::now_ms();

        // --- час ---
        if (now >= next_hour) {
            next_hour += hour_duration_ms;
            double avg = hourly_buf.average();
            if (hourly_buf.count() > 0) {
                hourly.append(now_hour_str(), avg);
                daily_buf.add(avg);
                std::cout << "hourly: avg=" << avg
                          << " (n=" << hourly_buf.count() << ")\n";
            }
            hourly_buf.clear();
        }

        // --- день ---
        if (now >= next_day) {
            next_day += day_duration_ms;
            if (daily_buf.count() > 0) {
                daily.append(now_date_str(), daily_buf.average());
                std::cout << "daily: avg=" << daily_buf.average() << "\n";
            }
            daily_buf.clear();
        }

        // --- ротация ---
        if (now >= next_rot_m) {
            next_rot_m += rotate_meas_ms;
            meas.rotate();
            std::cout << "rotated measurements.log\n";
        }
        if (now >= next_rot_h) {
            next_rot_h += rotate_hourly_ms;
            hourly.rotate();
            std::cout << "rotated hourly.log\n";
        }
        if (now >= next_rot_d) {
            next_rot_d += rotate_daily_ms;
            daily.rotate();
            std::cout << "rotated daily.log\n";
        }
    }

    if (reader.joinable()) reader.join();
    channel::close();
    return 0;
}