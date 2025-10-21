package org.itmo;

import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;

public class Alert5SingleThread {

    private static final Path OUTPUT_FILE = Paths.get("out.txt");  // строго out.txt по условию
    private static final int ERROR_THRESHOLD = 5;

    public static void main(String[] args) throws IOException {
        var INPUT_DIR = Paths.get(args[0]);
        var startTime = System.currentTimeMillis();
        Map<String, Map<Long, Integer>> counts = new HashMap<>();  // ip -> (minuteStart -> count)
        Map<String, String> ipPool = new HashMap<>();              // интернирование ip-строк для экономии памяти

        if (!Files.isDirectory(INPUT_DIR)) {
            throw new IllegalArgumentException("INPUT_DIR is not a directory: " + INPUT_DIR.toAbsolutePath());
        }

        try (DirectoryStream<Path> ds = Files.newDirectoryStream(INPUT_DIR)) {
            for (Path p : ds) {
                if (!Files.isRegularFile(p)) continue; // только файлы, без рекурсии
                readFile(p, counts, ipPool);
            }
        }

        // Собираем алерты
        List<Alert> alerts = new ArrayList<>();
        for (Map.Entry<String, Map<Long, Integer>> eIp : counts.entrySet()) {
            String ip = eIp.getKey();
            for (Map.Entry<Long, Integer> eMin : eIp.getValue().entrySet()) {
                int c = eMin.getValue();
                if (c >= ERROR_THRESHOLD) {
                    alerts.add(new Alert(ip, eMin.getKey(), c));
                }
            }
        }

        // Сортировка: по ip (лексикографически), затем по window_start (возрастание)
        alerts.sort(Comparator
                .comparing((Alert a) -> a.ip)
                .thenComparingLong(a -> a.windowStart));

        // Запись в out.txt (JSON Lines)
        try (BufferedWriter w = Files.newBufferedWriter(
                OUTPUT_FILE, StandardCharsets.UTF_8,
                StandardOpenOption.CREATE, StandardOpenOption.TRUNCATE_EXISTING)) {
            StringBuilder sb = new StringBuilder(128);
            for (Alert a : alerts) {
                long windowEnd = a.windowStart + 59;
                sb.setLength(0);
                sb.append("{\"type\":\"alert\",\"ip\":\"")
                        .append(a.ip) // IPv4 — безопасно, без экранирования
                        .append("\",\"window_start\":")
                        .append(a.windowStart)
                        .append(",\"window_end\":")
                        .append(windowEnd)
                        .append(",\"error_count\":")
                        .append(a.count)
                        .append("}\n");
                w.write(sb.toString());
            }
        }

        var endTime = System.currentTimeMillis();
        System.out.println("Done. Alerts written to " + OUTPUT_FILE.toAbsolutePath());
        System.out.println("Total time: " + (endTime - startTime) + " ms");
    }

    private static void readFile(Path file, Map<String, Map<Long, Integer>> counts, Map<String, String> ipPool) throws IOException {
        try (BufferedReader br = Files.newBufferedReader(file, StandardCharsets.UTF_8)) {
            String line;
            while ((line = br.readLine()) != null) {
                parseAndAccumulate(line, counts, ipPool);
            }
        }
    }

    private static void parseAndAccumulate(String line, Map<String, Map<Long, Integer>> counts, Map<String, String> ipPool) {
        // Формат:
        // <timestamp> userId=<user> ip=<ip> level=<LEVEL> msg="<...>"
        // Нам нужны: timestamp, ip, level
        int s1 = line.indexOf(' ');
        if (s1 <= 0) return;

        long ts;
        try {
            ts = Long.parseLong(line.substring(0, s1));
        } catch (NumberFormatException ex) {
            return; // по условию валидно, но на всякий случай
        }

        int pos = s1 + 1;

        // userId=...
        int spaceAfterUser = line.indexOf(' ', pos);
        if (spaceAfterUser < 0) return;

        // ip=...
        int ipFieldStart = spaceAfterUser + 1; // позиция 'i' в "ip="
        if (ipFieldStart + 3 >= line.length() || !line.startsWith("ip=", ipFieldStart)) return;
        int spaceAfterIp = line.indexOf(' ', ipFieldStart);
        if (spaceAfterIp < 0) return;
        String ipRaw = line.substring(ipFieldStart + 3, spaceAfterIp);
        // Интернируем ip (уменьшаем число дубликатов строк в памяти)
        String ip = ipPool.computeIfAbsent(ipRaw, k -> k);

        // level=...
        int levelFieldStart = spaceAfterIp + 1;
        if (levelFieldStart + 6 >= line.length() || !line.startsWith("level=", levelFieldStart)) return;
        int spaceAfterLevel = line.indexOf(' ', levelFieldStart);
        String level = (spaceAfterLevel < 0)
                ? line.substring(levelFieldStart + 6)
                : line.substring(levelFieldStart + 6, spaceAfterLevel);

        if (!"ERROR".equals(level)) return;

        long minuteStart = ts - (ts % 60);

        Map<Long, Integer> byMinute = counts.computeIfAbsent(ip, k -> new HashMap<>());
        byMinute.merge(minuteStart, 1, Integer::sum);
    }

    private static final class Alert {
        final String ip;
        final long windowStart;
        final int count;
        Alert(String ip, long windowStart, int count) {
            this.ip = ip; this.windowStart = windowStart; this.count = count;
        }
    }
}
