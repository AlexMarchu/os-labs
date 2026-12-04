#include "log.h"
#include <cstdio>
#include <ctime>
#include <chrono>

// ---------------------------------------------------------------------------
// Публичные утилиты времени
// ---------------------------------------------------------------------------

std::string now_str_ms() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  now.time_since_epoch()).count() % 1000;

    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif

    char buf[32];
    std::snprintf(buf, sizeof(buf),
                  "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                  tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
                  tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec,
                  static_cast<int>(ms));
    return std::string(buf);
}

std::string now_hour_str() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf),
                  "%04d-%02d-%02d %02d:00:00",
                  tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
                  tm_buf.tm_hour);
    return std::string(buf);
}

std::string now_date_str() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf),
                  "%04d-%02d-%02d",
                  tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday);
    return std::string(buf);
}

// ---------------------------------------------------------------------------
// Внутренние парсеры (только для log.cpp)
// ---------------------------------------------------------------------------

namespace {

bool parse_measurement_time(const std::string& line, std::time_t& out_t) {
    if (line.size() < 19) return false;
    std::tm tm_buf{};
    int y, mo, d, h, mi, s;
    if (std::sscanf(line.c_str(), "%d-%d-%d %d:%d:%d",
                    &y, &mo, &d, &h, &mi, &s) != 6) return false;
    tm_buf.tm_year = y - 1900;
    tm_buf.tm_mon  = mo - 1;
    tm_buf.tm_mday = d;
    tm_buf.tm_hour = h;
    tm_buf.tm_min  = mi;
    tm_buf.tm_sec  = s;
    tm_buf.tm_isdst = -1;
    out_t = std::mktime(&tm_buf);
    return out_t != (std::time_t)-1;
}

bool parse_hour_time(const std::string& line, std::time_t& out_t) {
    return parse_measurement_time(line, out_t);
}

bool parse_date_time(const std::string& line, std::time_t& out_t) {
    if (line.size() < 10) return false;
    std::tm tm_buf{};
    int y, mo, d;
    if (std::sscanf(line.c_str(), "%d-%d-%d", &y, &mo, &d) != 3) return false;
    tm_buf.tm_year = y - 1900;
    tm_buf.tm_mon  = mo - 1;
    tm_buf.tm_mday = d;
    tm_buf.tm_hour = 0;
    tm_buf.tm_min  = 0;
    tm_buf.tm_sec  = 0;
    tm_buf.tm_isdst = -1;
    out_t = std::mktime(&tm_buf);
    return out_t != (std::time_t)-1;
}

} // namespace

// ---------------------------------------------------------------------------
// AverageBuffer
// ---------------------------------------------------------------------------

void AverageBuffer::add(double v) {
    std::lock_guard<std::mutex> lk(mtx_);
    values_.push_back(v);
}

double AverageBuffer::average() const {
    std::lock_guard<std::mutex> lk(mtx_);
    if (values_.empty()) return 0.0;
    double s = 0.0;
    for (double v : values_) s += v;
    return s / static_cast<double>(values_.size());
}

void AverageBuffer::clear() {
    std::lock_guard<std::mutex> lk(mtx_);
    values_.clear();
}

std::size_t AverageBuffer::count() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return values_.size();
}

// ---------------------------------------------------------------------------
// LogFile
// ---------------------------------------------------------------------------

LogFile::~LogFile() { close(); }

bool LogFile::open(const std::string& path) {
    std::lock_guard<std::mutex> lk(mtx_);
    path_ = path;
    file_.open(path, std::ios::out | std::ios::app);
    return file_.is_open();
}

bool LogFile::is_open() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return file_.is_open();
}

void LogFile::write(const std::string& line) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!file_.is_open()) return;
    file_ << line << '\n';
    file_.flush();
}

void LogFile::rewrite(const std::vector<std::string>& lines) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!file_.is_open()) return;

    file_.close();
    file_.open(path_, std::ios::out | std::ios::trunc);
    if (!file_.is_open()) return;

    for (const auto& l : lines) {
        file_ << l << '\n';
    }
    file_.flush();
}

std::vector<std::string> LogFile::read_all() const {
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<std::string> result;
    std::ifstream in(path_);
    if (!in.is_open()) return result;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty()) result.push_back(line);
    }
    return result;
}

void LogFile::close() {
    std::lock_guard<std::mutex> lk(mtx_);
    if (file_.is_open()) file_.close();
}

// ---------------------------------------------------------------------------
// MeasurementsLog
// ---------------------------------------------------------------------------

bool MeasurementsLog::open(const std::string& path) {
    return file_.open(path);
}

void MeasurementsLog::append(double temp) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.2f", temp);
    file_.write(now_str_ms() + ", " + buf);
}

void MeasurementsLog::rotate() {
    std::time_t now = std::time(nullptr);
    std::time_t cutoff = now - 24 * 3600;

    auto lines = file_.read_all();
    std::vector<std::string> kept;
    kept.reserve(lines.size());
    for (const auto& l : lines) {
        std::time_t t;
        if (!parse_measurement_time(l, t)) continue;
        if (t >= cutoff) kept.push_back(l);
    }
    file_.rewrite(kept);
}

// ---------------------------------------------------------------------------
// HourlyLog
// ---------------------------------------------------------------------------

bool HourlyLog::open(const std::string& path) {
    return file_.open(path);
}

void HourlyLog::append(const std::string& hour_str, double avg_temp) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.2f", avg_temp);
    file_.write(hour_str + ", " + buf);
}

void HourlyLog::rotate() {
    std::time_t now = std::time(nullptr);
    std::time_t cutoff = now - 30 * 24 * 3600;

    auto lines = file_.read_all();
    std::vector<std::string> kept;
    for (const auto& l : lines) {
        std::time_t t;
        if (!parse_hour_time(l, t)) continue;
        if (t >= cutoff) kept.push_back(l);
    }
    file_.rewrite(kept);
}

// ---------------------------------------------------------------------------
// DailyLog
// ---------------------------------------------------------------------------

bool DailyLog::open(const std::string& path) {
    return file_.open(path);
}

void DailyLog::append(const std::string& date_str, double avg_temp) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.2f", avg_temp);
    file_.write(date_str + ", " + buf);
}

void DailyLog::rotate() {
    std::time_t now = std::time(nullptr);
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &now);
#else
    localtime_r(&now, &tm_buf);
#endif
    std::tm jan1 = tm_buf;
    jan1.tm_mon  = 0;
    jan1.tm_mday = 1;
    jan1.tm_hour = 0;
    jan1.tm_min  = 0;
    jan1.tm_sec  = 0;
    jan1.tm_isdst = -1;
    std::time_t cutoff = std::mktime(&jan1);

    auto lines = file_.read_all();
    std::vector<std::string> kept;
    for (const auto& l : lines) {
        std::time_t t;
        if (!parse_date_time(l, t)) continue;
        if (t >= cutoff) kept.push_back(l);
    }
    file_.rewrite(kept);
}