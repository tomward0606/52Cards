// Save files: a readable key=value text format, written atomically.
#pragma once
#include <filesystem>
#include <map>
#include <string>

#include "rules.hpp"

namespace fc {

constexpr int kSaveVersion = 4;  // 2: endgame (meta.*); 3: Tidy Piles (level.sort); 4: stickers

std::string serializeGame(const GameState& s);
// Unknown keys are ignored and missing keys keep their defaults, so older and
// newer saves both load. Returns false if the text is not a 52 Cards save.
bool deserializeGame(const std::string& text, GameState& out);

// Generic key=value helpers (also used for settings).
std::map<std::string, std::string> parseKeyValues(const std::string& text);

// Where saves live: %APPDATA%\52 Cards, ~/Library/Application Support/52 Cards
// or $XDG_DATA_HOME/52cards (~/.local/share/52cards). setDataDir overrides it.
void setDataDir(const std::filesystem::path& dir);
std::filesystem::path dataDir();

bool readTextFile(const std::filesystem::path& path, std::string& out);
// Writes to a temporary file and renames it over the target, keeping the
// previous version as <name>.bak, so a crash mid-write never loses progress.
bool writeTextFileAtomic(const std::filesystem::path& path, const std::string& text);

} // namespace fc
