// Native osu! (.osz / .osu) beatmap importer and archive extractor (using Windows built-in tar.exe).
#pragma once
#include <filesystem>
#include <map>
#include <string>

struct OszImportResult {
    bool ok = false;
    int beatmapsCreated = 0;
    std::filesystem::path folder;
    std::filesystem::path firstBeatmap;
    std::string message;
};

// Extracts any .zip / .osz / .osk archive into destDir using Windows' built-in tar.exe.
bool extractZipArchive(const std::filesystem::path& archivePath, const std::filesystem::path& destDir, std::string& error);

// Extracts an .osz archive into beatmapsRoot/<song_folder>/ and converts every osu!standard .osu file into a .beatmap.
// starsByVersion: optional map of lowercased difficulty Version -> osu! star rating (e.g. 4.35f) to tag titles like "[4.4* Hard]".
OszImportResult importOszBeatmap(const std::filesystem::path& oszPath, const std::filesystem::path& beatmapsRoot,
    const std::map<std::string, float>& starsByVersion = {});

// True if the file extension is audio-only (.mp3, .wav, .m4a, .ogg, .flac, .aac).
bool isAudioOnlyPath(const std::filesystem::path& path);
