#ifndef LOG_H
#define LOG_H

#include <fstream>
#include <mutex>
#include <string>
#include <vector>
#include <cstddef>

// ---------------------------------------------------------------------------
// Утилиты времени (публичные, используются в main.cpp)
// ---------------------------------------------------------------------------

// "YYYY-MM-DD HH:MM:SS.mmm"
std::string now_str_ms();

// "YYYY-MM-DD HH:00:00"
std::string now_hour_str();

// "YYYY-MM-DD"
std::string now_date_str();

// ---------------------------------------------------------------------------
// Потокобезопасный буфер для среднего
// ---------------------------------------------------------------------------

class AverageBuffer {
public:
    void   add(double v);
    double average() const;
    void   clear();
    std::size_t count() const;

private:
    mutable std::mutex  mtx_;
    std::vector<double> values_;
};

// ---------------------------------------------------------------------------
// Базовый файл-лог: append + мьютекс
// ---------------------------------------------------------------------------

class LogFile {
public:
    LogFile() = default;
    ~LogFile();

    bool open(const std::string& path);
    bool is_open() const;

    void write(const std::string& line);
    void rewrite(const std::vector<std::string>& lines);

    std::vector<std::string> read_all() const;
    void close();

    const std::string& path() const { return path_; }

private:
    std::string   path_;
    std::ofstream file_;
    mutable std::mutex mtx_;
};

// ---------------------------------------------------------------------------
// Три конкретных лога
// ---------------------------------------------------------------------------

// Измерения: "YYYY-MM-DD HH:MM:SS.mmm, temp", хранит 24 часа.
class MeasurementsLog {
public:
    bool open(const std::string& path);
    void append(double temp);
    void rotate();
    LogFile& file() { return file_; }

private:
    LogFile file_;
};

// Средние за час: "YYYY-MM-DD HH:00:00, avg", хранит 30 дней.
class HourlyLog {
public:
    bool open(const std::string& path);
    void append(const std::string& hour_str, double avg_temp);
    void rotate();
    LogFile& file() { return file_; }

private:
    LogFile file_;
};

// Средние за день: "YYYY-MM-DD, avg", хранит текущий год.
class DailyLog {
public:
    bool open(const std::string& path);
    void append(const std::string& date_str, double avg_temp);
    void rotate();
    LogFile& file() { return file_; }

private:
    LogFile file_;
};

#endif // LOG_H