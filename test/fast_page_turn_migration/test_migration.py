#!/usr/bin/env python3
"""Regression tests for Fast Page Turn / Text Anti-Aliasing settings migration."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def extract_block(source, start_marker):
    start = source.index(start_marker)
    end = source.index('\n\n', start)
    return source[start:end]


def harness():
    settings_cpp = (ROOT / 'src/CrossPointSettings.cpp').read_text(encoding='utf-8')
    from_json_block = extract_block(settings_cpp, '  if (importingCrossPoint || doc["fastPageTurn"].isNull()) {')
    binary_block = re.search(
        r'serialization::readPod\(inputFile,\s*textAntiAliasing\);\s*fastPageTurn\s*=\s*textAntiAliasing\s*\?\s*0\s*:\s*1;',
        settings_cpp,
    ).group()

    return r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cstdint>
#include <fstream>
#include <string>

namespace serialization {
template <typename T>
void readPod(std::ifstream& file, T& out) {
  file.read(reinterpret_cast<char*>(&out), sizeof(T));
}
}  // namespace serialization

struct CrossPointSettings {
  uint8_t textAntiAliasing = 0;
  uint8_t fastPageTurn = 1;

  static uint8_t clampToggle(const uint8_t value, const uint8_t fallback) {
    return value < 2 ? value : fallback;
  }

  void toJson(JsonDocument& doc) const {
    doc["textAntiAliasing"] = textAntiAliasing;
    doc["fastPageTurn"] = fastPageTurn;
  }

  bool fromJson(JsonVariantConst doc, bool& needsResave, const bool importingCrossPoint = false) {
    needsResave = false;
    textAntiAliasing = clampToggle(doc["textAntiAliasing"] | textAntiAliasing, textAntiAliasing);
    fastPageTurn = clampToggle(doc["fastPageTurn"] | fastPageTurn, fastPageTurn);
''' + from_json_block + r'''
    return true;
  }

  bool loadFromBinaryFile(const std::string& path) {
    std::ifstream inputFile(path, std::ios::binary);
    if (!inputFile.is_open()) return false;
    ''' + binary_block + r'''
    return inputFile.good();
  }
};

int main(int argc, char** argv) {
  assert(argc >= 4);
  const std::string mode = argv[1];
  const std::string path = argv[2];

  if (mode == "json") {
    const bool expectResave = std::string(argv[3]) == "1";
    const bool importingCrossPoint = (argc >= 5) && (std::string(argv[4]) == "1");
    JsonDocument doc;
    std::ifstream input(path);
    assert(!deserializeJson(doc, input));
    input.close();

    CrossPointSettings settings;
    bool needsResave = false;
    assert(settings.fromJson(doc.as<JsonVariantConst>(), needsResave, importingCrossPoint));
    assert(needsResave == expectResave);

    if (needsResave) {
      JsonDocument outDoc;
      settings.toJson(outDoc);
      std::ofstream output(path);
      serializeJson(outDoc, output);
    }
    return 0;
  }

  if (mode == "binary") {
    const uint8_t expectedAa = static_cast<uint8_t>(std::stoi(argv[3]));
    const uint8_t expectedFast = expectedAa ? 0 : 1;
    CrossPointSettings settings;
    assert(settings.loadFromBinaryFile(path));
    assert(settings.textAntiAliasing == expectedAa);
    assert(settings.fastPageTurn == expectedFast);
    return 0;
  }

  return 2;
}
'''


def run_case(binary, json_path, initial, expected_fast, expected_aa, expect_resave_first, importing_crosspoint=False):
    json_path.write_text(json.dumps(initial), encoding='utf-8')
    cmd = [str(binary), 'json', str(json_path), '1' if expect_resave_first else '0']
    if importing_crosspoint:
        cmd.append('1')
    subprocess.run(cmd, check=True)
    if expect_resave_first:
        saved = json.loads(json_path.read_text(encoding='utf-8'))
        assert saved['fastPageTurn'] == expected_fast, f'got {saved}'
        assert saved['textAntiAliasing'] == expected_aa, f'got {saved}'
        # Second boot must be stable and must not request another resave.
        subprocess.run([str(binary), 'json', str(json_path), '0'], check=True)
        saved2 = json.loads(json_path.read_text(encoding='utf-8'))
        assert saved2 == saved, f'second boot mutated settings: {saved2}'


def run(cxx, arduinojson):
    with tempfile.TemporaryDirectory(prefix='fast-page-turn-migration-') as directory:
        work = Path(directory)
        source = work / 'test_migration.cpp'
        source.write_text(harness(), encoding='utf-8')
        binary = work / 'test_migration.exe'
        subprocess.run(
            [cxx, '-std=c++20', '-Wall', '-Wextra', '-Werror', '-I', arduinojson, str(source), '-o', str(binary)],
            check=True,
        )

        json_path = work / 'crossink-settings.json'

        # 1. Explicit fastPageTurn=0, AA=1 -> stays enabled, no resave.
        run_case(binary, json_path, {'textAntiAliasing': 1, 'fastPageTurn': 0}, 0, 1, False)
        # 2. Explicit fastPageTurn=1, AA=0 -> stays fast, no resave.
        run_case(binary, json_path, {'textAntiAliasing': 0, 'fastPageTurn': 1}, 1, 0, False)
        # 3. Missing fastPageTurn, explicit textAntiAliasing=1 -> forced to fastPageTurn=1, AA=0.
        run_case(binary, json_path, {'textAntiAliasing': 1}, 1, 0, True)
        # 4. Missing fastPageTurn -> default fastPageTurn=1, AA=0.
        run_case(binary, json_path, {}, 1, 0, True)
        # 5. Contradictory values -> canonicalize textAntiAliasing to !fastPageTurn.
        run_case(binary, json_path, {'fastPageTurn': 1, 'textAntiAliasing': 1}, 1, 0, True)
        run_case(binary, json_path, {'fastPageTurn': 0, 'textAntiAliasing': 0}, 0, 1, True)
        # 6. Importing CrossPoint settings -> forced to fastPageTurn=1, AA=0.
        run_case(binary, json_path, {'fastPageTurn': 0, 'textAntiAliasing': 1}, 1, 0, True, importing_crosspoint=True)

        # 7. Legacy binary settings.bin migration preserves AA byte and derives fastPageTurn.
        bin_path = work / 'settings.bin'
        for aa_byte in (0, 1):
            bin_path.write_bytes(bytes([aa_byte]))
            subprocess.run([str(binary), 'binary', str(bin_path), str(aa_byte)], check=True)

        print('FastPageTurnMigrationRegression: all cases passed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', required=True)
    parser.add_argument('--arduinojson', required=True)
    args = parser.parse_args()
    run(args.cxx, args.arduinojson)
