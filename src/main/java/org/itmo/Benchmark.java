package org.itmo;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.nio.file.StandardCopyOption;
import java.util.Arrays;
import java.util.stream.Collectors;

public class Benchmark {

    public static void main(String[] args) throws IOException {
        var dirs = Arrays.stream(Paths.get(".").toFile().listFiles()).filter(file -> file.getName().startsWith("logs")).toList();
        long timeSerial = 0L;
        long timeParallel = 0L;
        Path source = Paths.get("out.txt");
        Path target = Paths.get("out1.txt");

        for(File dir : dirs) {
            Files.deleteIfExists(source);
            Files.deleteIfExists(target);
            System.out.println("Starting serial handling of " + dir.getName());
            var startTime = System.currentTimeMillis();
            Alert5SingleThread.main(new String[]{dir.getAbsolutePath()});
            var endTime = System.currentTimeMillis();
            // Копируем файл
            Files.copy(source, target, StandardCopyOption.REPLACE_EXISTING);
            Files.delete(source);
            timeSerial +=  (endTime - startTime);
            System.out.println("Serial handling of " + dir.getName() + " finished");

            System.out.println("-----");
            startTime = System.currentTimeMillis();
            //Starting parallel handling
            System.out.println("Starting parallel handling of " + dir.getName());
            Alert5SingleThread.main(new String[]{dir.getAbsolutePath()});
            endTime = System.currentTimeMillis();
            // Копируем файл
            timeParallel +=  (endTime - startTime);


            // Проверяем, совпадает ли содержимое
            byte[] file1 = Files.readAllBytes(source);
            byte[] file2 = Files.readAllBytes(target);

            if (Arrays.equals(file1, file2)) {
                System.out.println("✅ Файлы идентичны");
            } else {
                System.out.println("❌ Файлы различаются");
            }
            System.out.println("----------------");
        }
        System.out.println("Total serial time: " + timeSerial);
        System.out.println("Total parallel time: " + timeParallel);
    }


}
