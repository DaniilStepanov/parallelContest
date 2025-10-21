#include <filesystem>
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>
#include <algorithm>
#include <system_error>
#include <cstdint>

namespace fs = std::filesystem;

// Прототип из alert_solution.cpp
namespace alert_logic {
    bool generateAlerts(const fs::path& inputDir);
}

// Заглушки: пока parallel == serial (для теста)
static bool handleSerial(const fs::path& dir) {
    return alert_logic::generateAlerts(dir);
}
static bool handleParallel(const fs::path& dir) {
    return alert_logic::generateAlerts(dir); // позже замените на параллельную версию
}

static std::vector<uint8_t> readAllBytes(const fs::path& p, std::error_code& ec) {
    ec.clear();
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        ec = std::make_error_code(std::errc::no_such_file_or_directory);
        return {};
    }
    in.seekg(0, std::ios::end);
    std::streamoff size = in.tellg();
    in.seekg(0, std::ios::beg);
    if (size < 0) size = 0;

    std::vector<uint8_t> data(static_cast<size_t>(size));
    if (size > 0) {
        in.read(reinterpret_cast<char*>(data.data()), size);
        if (!in) {
            ec = std::make_error_code(std::errc::io_error);
            return {};
        }
    }
    return data;
}

int main() {
    try {
        std::vector<fs::path> dirs;
        for (const auto& entry : fs::directory_iterator(fs::current_path().parent_path())) {
            const auto name = entry.path().filename().string();
            if (entry.is_directory() && name.rfind("logs", 0) == 0) {
                dirs.push_back(entry.path());
            }
        }
        std::sort(dirs.begin(), dirs.end());

        using clock = std::chrono::steady_clock;
        uint64_t timeSerialMs = 0;
        uint64_t timeParallelMs = 0;

        const fs::path source = "out.txt";
        const fs::path target = "out1.txt";

        for (const auto& dir : dirs) {
            std::error_code ec;

            fs::remove(source, ec);
            fs::remove(target, ec);

            std::cout << "Starting serial handling of " << dir.filename().string() << "\n";
            auto t0 = clock::now();
            bool okSerial = handleSerial(dir);
            auto t1 = clock::now();
            timeSerialMs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());

            if (!okSerial) {
                std::cerr << "Serial handler failed for: " << dir << "\n";
                continue;
            }
            if (!fs::exists(source)) {
                std::cerr << "Serial handler didn't produce " << source << " for: " << dir << "\n";
                continue;
            }

            // Копируем out.txt -> out1.txt
            fs::copy_file(source, target, fs::copy_options::overwrite_existing, ec);
            if (ec) {
                std::cerr << "Failed to copy " << source << " to " << target << ": " << ec.message() << "\n";
                continue;
            }
            fs::remove(source, ec); // удаляем исходный, чтобы следующий прогон создал новый

            std::cout << "Serial handling of " << dir.filename().string() << " finished\n";
            std::cout << "-----\n";

            std::cout << "Starting parallel handling of " << dir.filename().string() << "\n";
            t0 = clock::now();
            bool okParallel = handleParallel(dir);
            t1 = clock::now();
            timeParallelMs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());

            if (!okParallel) {
                std::cerr << "Parallel handler failed for: " << dir << "\n";
                continue;
            }
            if (!fs::exists(source)) {
                std::cerr << "Parallel handler didn't produce " << source << " for: " << dir << "\n";
                continue;
            }

            // Сравниваем содержимое out.txt (после parallel) и out1.txt (после serial)
            std::error_code ec1, ec2;
            auto file1 = readAllBytes(source, ec1);
            auto file2 = readAllBytes(target, ec2);

            if (!ec1 && !ec2 && file1 == file2) {
                std::cout << "✅ Файлы идентичны\n";
            } else {
                std::cout << "❌ Файлы различаются\n";
            }
            std::cout << "----------------\n";
        }

        std::cout << "Total serial time: " << timeSerialMs << " ms\n";
        std::cout << "Total parallel time: " << timeParallelMs << " ms\n";

    } catch (const std::exception& ex) {
        std::cerr << "Unhandled exception: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}