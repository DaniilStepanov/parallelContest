#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <string>
#include <string_view>
#include <algorithm>
#include <iostream>

namespace fs = std::filesystem;

namespace alert_logic {

static constexpr const char* OUTPUT_FILE = "out.txt"; // строго out.txt
static constexpr int ERROR_THRESHOLD = 5;

struct Alert {
    std::string ip;
    long long windowStart;
    int count;
};

static inline void parseAndAccumulate(
    const std::string& line,
    std::unordered_map<std::string, std::unordered_map<long long, int>>& counts
) {
    std::string_view sv(line);
    if (!sv.empty() && sv.back() == '\r') {
        sv = sv.substr(0, sv.size() - 1);
    }

    // Формат:
    // <timestamp> userId=<user> ip=<ip> level=<LEVEL> msg="<...>"

    size_t s1 = sv.find(' ');
    if (s1 == std::string_view::npos || s1 == 0) return;

    long long ts = 0;
    try {
        ts = std::stoll(std::string(sv.substr(0, s1)));
    } catch (...) {
        return;
    }

    // userId=... (пропускаем до пробела)
    size_t spaceAfterUser = sv.find(' ', s1 + 1);
    if (spaceAfterUser == std::string_view::npos) return;

    // ip=...
    size_t ipFieldStart = spaceAfterUser + 1;
    if (ipFieldStart + 3 >= sv.size() || sv.compare(ipFieldStart, 3, "ip=") != 0) return;
    size_t spaceAfterIp = sv.find(' ', ipFieldStart);
    if (spaceAfterIp == std::string_view::npos) return;
    std::string ip(sv.substr(ipFieldStart + 3, spaceAfterIp - (ipFieldStart + 3)));

    // level=...
    size_t levelFieldStart = spaceAfterIp + 1;
    if (levelFieldStart + 6 > sv.size() || sv.compare(levelFieldStart, 6, "level=") != 0) return;
    size_t spaceAfterLevel = sv.find(' ', levelFieldStart);
    std::string level = (spaceAfterLevel == std::string_view::npos)
                        ? std::string(sv.substr(levelFieldStart + 6))
                        : std::string(sv.substr(levelFieldStart + 6, spaceAfterLevel - (levelFieldStart + 6)));

    if (level != "ERROR") return;

    long long minuteStart = ts - (ts % 60);

    auto& byMinute = counts[ip];
    byMinute[minuteStart] += 1;
}

static inline void readFile(
    const fs::path& file,
    std::unordered_map<std::string, std::unordered_map<long long, int>>& counts
) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return;

    std::string line;
    while (std::getline(in, line)) {
        parseAndAccumulate(line, counts);
    }
}

bool generateAlerts(const fs::path& inputDir) {
    if (!fs::is_directory(inputDir)) {
        std::cerr << "INPUT_DIR is not a directory: " << fs::absolute(inputDir) << "\n";
        return false;
    }

    std::unordered_map<std::string, std::unordered_map<long long, int>> counts;

    for (const auto& entry : fs::directory_iterator(inputDir)) {
        if (!entry.is_regular_file()) continue;
        readFile(entry.path(), counts);
    }

    // Собираем алерты по порогу
    std::vector<Alert> alerts;
    alerts.reserve(1024);

    for (auto& [ip, byMinute] : counts) {
        for (auto& [minuteStart, c] : byMinute) {
            if (c >= ERROR_THRESHOLD) {
                alerts.push_back(Alert{ip, minuteStart, c});
            }
        }
    }

    // Сортировка: по ip, затем по window_start
    std::sort(alerts.begin(), alerts.end(), [](const Alert& a, const Alert& b) {
        if (a.ip != b.ip) return a.ip < b.ip;
        return a.windowStart < b.windowStart;
    });

    // Запись в out.txt (JSON Lines)
    std::ofstream out(OUTPUT_FILE, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::cerr << "Failed to open " << OUTPUT_FILE << " for write\n";
        return false;
    }

    for (const auto& a : alerts) {
        long long windowEnd = a.windowStart + 59;
        out << "{\"type\":\"alert\",\"ip\":\""
            << a.ip
            << "\",\"window_start\":"
            << a.windowStart
            << ",\"window_end\":"
            << windowEnd
            << ",\"error_count\":"
            << a.count
            << "}\n";
    }

    return true;
}

}