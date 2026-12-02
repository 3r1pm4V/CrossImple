"""Host regression for Metalio playback with real Sonic and mocked I2S/FreeRTOS."""

from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
root = Path(__file__).resolve().parents[2]
sdk = root / "freeink-sdk/libs/hardware"

def test_playback():
    with TemporaryDirectory(prefix="metalio-output-") as temp:
        tmp = Path(temp)
        (tmp / "freertos").mkdir()
        (tmp / "freertos/FreeRTOS.h").write_text("#pragma once\n#include <cstdint>\nusing TickType_t = uint32_t;\n#define pdMS_TO_TICKS(ms) (ms)\n")
        (tmp / "freertos/task.h").write_text("#pragma once\n#include \"FreeRTOS.h\"\ninline TickType_t ticks = 0;\ninline TickType_t xTaskGetTickCount() { return ticks; }\ninline void vTaskDelay(TickType_t delay) { ticks += delay; }\n")
        (tmp / "test.cpp").write_text(r"""
    #include "MetalioPlayback.h"
    #include <cstdio>
    #include <cstdlib>
    #include <array>
    #define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (0)
    int main() {
      std::atomic<bool> stop{false};
      FakeChannel channel{true, true, false};
      int16_t scratch[64]{};
      int32_t slots[64]{};
      std::array<int16_t, 240> input;
      for (size_t i = 0; i < input.size(); ++i) input[i] = static_cast<int16_t>((i % 31) * 100);
      int16_t unity[] = {123, 456};
      auto makeOutput = [&]() { return metalioPlayback::Output(&channel, 1, scratch, slots, 32, stop); };
      {
        auto output = makeOutput();
        CHECK(output.play(input.data(), input.size(), 0.75f, 100));
        CHECK(output.flush(100));
      }
      const auto expected = writtenSlots;
      CHECK(!expected.empty());
      writtenSlots.clear();
      auto output = makeOutput();
      CHECK(output.play(input.data(), input.size(), 0.75f, 100));
      CHECK(output.play(unity, 2, 1, 100));
      CHECK(writtenSlots.size() == expected.size() + 4);
      CHECK(std::equal(expected.begin(), expected.end(), writtenSlots.begin()));
      CHECK(writtenSlots[expected.size()] == freeink::metalio::outputSample(123, 100));
      writtenSlots.clear();
      CHECK(output.drainSilence());
      CHECK(writtenSlots.size() == freeink::metalio::TX_DMA_FRAMES * 2);
      CHECK(std::all_of(writtenSlots.begin(), writtenSlots.end(), [](auto v) { return v == 0; }));
      writtenSlots.clear();
      partialWrite = true;
      CHECK(output.play(unity, 2, 1, 100) && writtenSlots.size() == 4);
      partialWrite = false;
      failWrite = true;
      auto start = ticks;
      CHECK(!output.play(unity, 2, 1, 100));
      CHECK(ticks - start == 200);
      CHECK(!output.drainSilence());
      stop = true;
      failWrite = false;
      writtenSlots.clear();
      CHECK(!output.play(unity, 2, 1, 100) && writtenSlots.empty());
      std::atomic<bool> running{true};
      start = ticks;
      CHECK(!metalioPlayback::waitForWorker(running) && ticks - start == 2000);
      running = false;
      CHECK(metalioPlayback::waitForWorker(running));
      std::puts("Sonic tail, speed transition, DMA silence, partial writes and stop deadlines passed.");
    }
    """)
        exe = tmp / "test.exe"
        obj = tmp / "sonic.obj"
        run(["clang", "-c", str(root / "lib/sonic/sonic.c"), "-o", str(obj)], check=True)
        paths = (tmp, root / "src/audio", root / "lib/sonic", sdk/"AudioManager/test/host/stubs",
                 sdk/"InputManager/test/host/metalio_stubs", sdk/"BoardConfig/include")
        run(["clang++", "-std=c++17", "-D_CRT_SECURE_NO_WARNINGS", "-DFREEINK_DEVICE_METALIO_EINK4=1",
             *("-I"+str(p) for p in paths), str(tmp/"test.cpp"), str(obj), "-o", str(exe)], check=True)
        run([str(exe)], check=True, timeout=15)


if __name__ == "__main__":
    test_playback()
