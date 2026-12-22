// onechanz - the English translation.
#pragma once

#include <atomic>
#include <filesystem>
#include <stop_token>
#include <string>

#include <rex/result.h>
#include <rex/types.h>

namespace rex::kernel {
class TitleRuntime;
}

namespace onechanz {

/**
 * english.bin next to the exe holds the translation: only the changed bytes, plus where the rest is in the
 * player's own files. The finished files go to <game_root>\English; the game's files are never changed.
 */
bool HasEnglishPatch();

// Whether <game_root>\English was built from the current english.bin (or, without one, exists).
bool EnglishReady(const std::filesystem::path& game_root);

/**
 * Builds <game_root>\English, and the names of the installed DLC in content. A game file that isn't the
 * original release is left out, so it stays Japanese. Returns false with the reason in message.
 */
bool BuildEnglish(const std::filesystem::path& game_root, const std::filesystem::path& content,
                  std::stop_token stop, std::atomic<rex::u64>& done, std::atomic<rex::u64>& total,
                  std::string& message);

// Applies the chosen language before the title starts, building the English files if they are missing.
rex::Result<void> ApplyLanguage(rex::kernel::TitleRuntime& title);

}  // namespace onechanz
