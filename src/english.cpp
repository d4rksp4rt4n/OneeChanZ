// onechanz - the English translation: builds the files from the player's own and puts them over the originals.
#include "english.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include <windows.h>

#include <bcrypt.h>
#include <lzx.h>
#include <mspack.h>

#include <rex/filesystem/file_system.h>
#include <rex/kernel/title_paths.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/path_settings.h>
#include <rex/xam/achievement_manager.h>

#include "achievements_en.h"
#include "port_settings.h"

namespace fs = std::filesystem;
using rex::u32;
using rex::u64;
using rex::u8;

namespace onechanz {
namespace {

using Bytes = std::vector<u8>;
using Digest = std::array<u8, 20>;

std::optional<Bytes> ReadAll(const fs::path& p) {
  std::ifstream f(p, std::ios::binary | std::ios::ate);
  if (!f) return std::nullopt;
  Bytes d(size_t(f.tellg()));
  f.seekg(0);
  if (!f.read(reinterpret_cast<char*>(d.data()), std::streamsize(d.size()))) return std::nullopt;
  return d;
}

bool WriteAll(const fs::path& p, std::span<const u8> d) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
  f.close();
  return bool(f);
}

Digest Sha1(std::span<const u8> d) {
  Digest out{};
  BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(d.data()), ULONG(d.size()), out.data(),
             ULONG(out.size()));
  return out;
}

u32 Be32(std::span<const u8> d, size_t p) {
  return u32(d[p]) << 24 | u32(d[p + 1]) << 16 | u32(d[p + 2]) << 8 | d[p + 3];
}
size_t Be16(std::span<const u8> d, size_t p) { return size_t(d[p]) << 8 | d[p + 1]; }

// ---- XCTD, the game's compressed files: LZX (32 KB frames, 128 KB window) in parts, each an independent
// stream. Every frame has a big-endian u16 size before it; the next part starts at a 128 KB boundary.
constexpr size_t kFrame = 0x8000, kPartAlign = 0x20000;

struct MemoryFile {
  u8* data;
  size_t size, pos;
};

void IgnoreMessage(mspack_file*, const char*, ...) {}

bool DecodeLzx(std::span<u8> in, std::span<u8> out) {
  static mspack_system system = {
      [](mspack_system*, const char*, int) -> mspack_file* { return nullptr; },
      [](mspack_file*) {},
      [](mspack_file* f, void* to, int n) {
        auto* m = reinterpret_cast<MemoryFile*>(f);
        const size_t count = std::min(size_t(n), m->size - m->pos);
        std::memcpy(to, m->data + m->pos, count);
        m->pos += count;
        return int(count);
      },
      [](mspack_file* f, void* from, int n) {
        auto* m = reinterpret_cast<MemoryFile*>(f);
        if (size_t(n) > m->size - m->pos) return -1;
        std::memcpy(m->data + m->pos, from, size_t(n));
        m->pos += size_t(n);
        return n;
      },
      [](mspack_file*, off_t, int) { return -1; },
      [](mspack_file* f) { return off_t(reinterpret_cast<MemoryFile*>(f)->pos); },
      IgnoreMessage,
      [](mspack_system*, size_t n) { return std::malloc(n); },
      [](void* p) { std::free(p); },
      [](void* from, void* to, size_t n) { std::memmove(to, from, n); },
      nullptr};
  MemoryFile source{in.data(), in.size(), 0}, target{out.data(), out.size(), 0};
  lzxd_stream* z = lzxd_init(&system, reinterpret_cast<mspack_file*>(&source),
                             reinterpret_cast<mspack_file*>(&target), 17, 0, int(kFrame), off_t(out.size()), 0);
  if (!z) return false;
  const int error = lzxd_decompress(z, off_t(out.size()));
  lzxd_free(z);
  return !error && target.pos == out.size();
}

std::optional<Bytes> DecodeParts(std::span<const u8> d, size_t pos, std::span<const u64> sizes) {
  u64 total = 0;
  for (u64 s : sizes) total += s;
  if (total > 1u << 30) return std::nullopt;
  // Walk the frames first: a wrong layout doesn't end exactly at the end of the file.
  std::vector<Bytes> parts;
  for (size_t i = 0; i < sizes.size(); ++i) {
    if (!sizes[i]) return std::nullopt;
    Bytes& part = parts.emplace_back();
    for (u64 k = 0; k < (sizes[i] + kFrame - 1) / kFrame; ++k) {
      if (pos + 2 > d.size()) return std::nullopt;
      const size_t n = Be16(d, pos);
      if (!n || pos + 2 + n > d.size()) return std::nullopt;
      part.insert(part.end(), d.begin() + pos + 2, d.begin() + pos + 2 + n);
      pos += 2 + n;
    }
    part.resize(part.size() + 64);  // the decoder reads ahead
    if (i + 1 < sizes.size()) pos = (pos + kPartAlign - 1) / kPartAlign * kPartAlign;
  }
  if (pos != d.size()) return std::nullopt;
  Bytes out(static_cast<size_t>(total));
  size_t at = 0;
  for (size_t i = 0; i < sizes.size(); ++i) {
    if (!DecodeLzx(parts[i], std::span(out).subspan(at, size_t(sizes[i])))) return std::nullopt;
    at += size_t(sizes[i]);
  }
  return out;
}

// The part sizes in the header are bit-packed, with a width that varies per file: try them all, the frames
// and the decoder tell which one is right.
std::optional<Bytes> Unpack(Bytes d) {
  static constexpr u8 kMagic[] = {0x0f, 0xf5, 0x12, 0xed};
  if (d.size() < 16 || std::memcmp(d.data(), kMagic, 4) != 0) return d;
  const size_t count = (Be32(d, 12) & 0xffff) >> 6;
  std::vector<u32> widths = d[13] & 0x40 ? std::vector<u32>{32, 20} : std::vector<u32>{20, 32};
  for (u32 w = 16; w < 33; ++w) widths.push_back(w);
  for (u32 w : widths) {
    const size_t end = 16 + (count * w + 7) / 8;
    if (!count || end > d.size()) continue;
    std::vector<u64> sizes(count);
    for (size_t bit = 0; bit < count * w; ++bit)
      sizes[bit / w] = sizes[bit / w] << 1 | (d[16 + bit / 8] >> (7 - bit % 8) & 1);
    if (auto out = DecodeParts(d, end, sizes)) return out;
    if (const size_t aligned = (end + 3) / 4 * 4; aligned != end)
      if (auto out = DecodeParts(d, aligned, sizes)) return out;
  }
  return std::nullopt;
}

// ---- english.bin (written by the translation's make_patch.py), little endian: "KZE1", the SHA-1 of what
// follows, u32 count, then per file: u16 path length, path; u32 size and SHA-1 of the unpacked original; the
// same of the result; u32 op count, ops; literals.
struct Op {
  u32 from, copy, literal;  // copy bytes of the original, then literal bytes
};
struct Entry {
  std::string path;
  u32 old_size, new_size;
  Digest old_hash, new_hash;
  std::vector<Op> ops;
  std::span<const u8> literals;
};

fs::path PatchFile() {
  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  return fs::path(exe).parent_path() / "english.bin";
}

std::optional<std::vector<Entry>> Parse(std::span<const u8> d) {
  size_t pos = 24;
  bool ok = d.size() >= 28 && std::memcmp(d.data(), "KZE1", 4) == 0;
  if (!ok) return std::nullopt;
  const Digest hash = Sha1(d.subspan(24));
  if (std::memcmp(hash.data(), &d[4], hash.size()) != 0) return std::nullopt;
  auto take = [&](void* to, size_t n) {
    if (!ok || n > d.size() - pos) return void(ok = false);
    std::memcpy(to, &d[pos], n);
    pos += n;
  };
  u32 count = 0;
  take(&count, 4);
  std::vector<Entry> entries;
  while (ok && entries.size() < count) {
    Entry& e = entries.emplace_back();
    rex::u16 length = 0;
    take(&length, 2);
    e.path.resize(length);
    take(e.path.data(), length);
    take(&e.old_size, 4), take(e.old_hash.data(), 20), take(&e.new_size, 4), take(e.new_hash.data(), 20);
    u32 ops = 0;
    take(&ops, 4);
    if (!ok || ops > (d.size() - pos) / sizeof(Op)) return std::nullopt;
    e.ops.resize(ops);
    take(e.ops.data(), ops * sizeof(Op));
    u64 literals = 0;
    for (const Op& op : e.ops) literals += op.literal;
    if (!ok || literals > d.size() - pos) return std::nullopt;
    e.literals = d.subspan(pos, size_t(literals));
    pos += size_t(literals);
    // Paths stay inside the English folder.
    const fs::path p(e.path);
    if (p.is_absolute() || p.has_root_name() || std::ranges::find(p, fs::path("..")) != p.end()) return std::nullopt;
  }
  if (!ok) return std::nullopt;
  return entries;
}

std::optional<Bytes> Apply(const Entry& e, std::span<const u8> original) {
  Bytes out;
  out.reserve(e.new_size);
  size_t literal = 0;
  for (const Op& op : e.ops) {
    if (u64(op.from) + op.copy > original.size()) return std::nullopt;
    out.insert(out.end(), original.begin() + op.from, original.begin() + op.from + op.copy);
    out.insert(out.end(), e.literals.begin() + literal, e.literals.begin() + literal + op.literal);
    literal += op.literal;
  }
  if (out.size() != e.new_size || Sha1(out) != e.new_hash) return std::nullopt;
  return out;
}

bool IsDlc(const Entry& e) { return e.path.starts_with("DLC/"); }

fs::path WithSuffix(fs::path p, const char* suffix) { return p += suffix; }

bool Current(const fs::path& game_root, std::span<const u8> patch) {
  const auto version = ReadAll(game_root / "English" / "version");
  return version && patch.size() >= 24 && std::ranges::equal(*version, patch.subspan(4, 20));
}

// Each translated file is mounted in place of the original of the same path.
rex::Result<void> LinkFiles(rex::filesystem::IFileSystem& files, const fs::path& english) {
  constexpr const char* kGame = "\\Device\\Harddisk0\\Partition1\\";  // what game: and d: point to
  constexpr const char* kEnglish = "\\Device\\English";
  if (auto r = files.Mount({kEnglish, rex::filesystem::ProviderType::kHostDirectory, english, {}, {}}); !r)
    return r;
  std::error_code ec;
  for (const auto& e : fs::recursive_directory_iterator(english, ec)) {
    const fs::path rel = e.path().lexically_relative(english);
    if (!e.is_regular_file(ec) || *rel.begin() == "DLC" || rel == "version") continue;
    const std::string guest = rel.string();
    if (auto r = files.Link(kGame + guest, std::string(kEnglish) + "\\" + guest); !r) return r;
  }
  return {};
}

// DLC names come from info*.txt in each installed package. English\DLC\<package>\ holds the English
// ones; the original is kept next to the installed file as .jp and put back for Japanese.
void SelectDlcNames(const fs::path& english, const fs::path& content, bool use_english) {
  std::error_code ec;
  for (const auto& e : fs::recursive_directory_iterator(english / "DLC", ec)) {
    if (!e.is_regular_file(ec)) continue;
    const fs::path installed = content / e.path().lexically_relative(english / "DLC");
    const fs::path original = WithSuffix(installed, ".jp");
    if (!fs::exists(installed, ec)) continue;
    if (!fs::exists(original, ec) && !fs::copy_file(installed, original, ec)) continue;
    const fs::path& wanted = use_english ? e.path() : original;
    if (ReadAll(wanted) != ReadAll(installed))
      fs::copy_file(wanted, installed, fs::copy_options::overwrite_existing, ec);
  }
}

// Strings baked into the executable: English\Sys\exe_text.bin, records of [u32 BE guest address]
// [u32 BE length][SHA-1 of the original bytes][new bytes]. A record whose original doesn't match is skipped.
void PatchStrings(rex::kernel::TitleRuntime& title, std::span<const u8> d) {
  for (size_t p = 0; p + 28 <= d.size();) {
    const u32 address = Be32(d, p), length = Be32(d, p + 4);
    if (length > 0x10000 || length > d.size() - p - 28 || address < 0x82000000u) break;
    u8* host = title.GetMembase().TranslateVirtual(address);
    const Digest hash = Sha1({host, length});
    if (std::memcmp(hash.data(), &d[p + 8], hash.size()) == 0) {
      DWORD old;
      VirtualProtect(host, length, PAGE_READWRITE, &old);
      std::memcpy(host, &d[p + 28], length);
      VirtualProtect(host, length, old, &old);
    }
    p += 28 + size_t(length);
  }
}

}  // namespace

bool HasEnglishPatch() {
  std::error_code ec;
  return fs::exists(PatchFile(), ec);
}

bool EnglishReady(const fs::path& game_root) {
  std::error_code ec;
  if (!HasEnglishPatch()) return fs::is_directory(game_root / "English", ec);
  std::ifstream f(PatchFile(), std::ios::binary);
  Bytes head(24);
  f.read(reinterpret_cast<char*>(head.data()), 24);
  return f && Current(game_root, head);
}

bool BuildEnglish(const fs::path& game_root, const fs::path& content, std::stop_token stop,
                  std::atomic<u64>& done, std::atomic<u64>& total, std::string& message) {
  const auto patch = ReadAll(PatchFile());
  const auto entries = patch ? Parse(*patch) : std::nullopt;
  if (!entries) {
    message = "english.bin is missing or damaged.";
    return false;
  }
  const fs::path english = game_root / "English";
  const bool current = Current(game_root, *patch);
  std::error_code ec;
  std::vector<const Entry*> work;
  u64 bytes = 0;
  for (const Entry& e : *entries) {
    if (current && (!IsDlc(e) || fs::exists(english / e.path, ec))) continue;
    work.push_back(&e);
    bytes += e.new_size;
  }
  total = bytes;
  if (work.empty()) return true;
  if (const fs::space_info space = fs::space(game_root, ec); !ec && space.available < bytes + (64u << 20)) {
    message = std::format("The English files need {} MB free.", (bytes >> 20) + 64);
    return false;
  }
  fs::remove(english / "version", ec);

  std::atomic<size_t> next{0};
  std::atomic<int> skipped{0};
  std::atomic<bool> failed{false};
  auto worker = [&] {
    for (size_t i; (i = next++) < work.size() && !stop.stop_requested() && !failed;) {
      const Entry& e = *work[i];
      const fs::path target = english / e.path;
      std::error_code error;
      std::optional<Bytes> original = Bytes{};
      if (IsDlc(e)) {
        const fs::path installed = content / fs::path(e.path).lexically_relative("DLC");
        const fs::path kept = WithSuffix(installed, ".jp");
        original = ReadAll(fs::exists(kept, error) ? kept : installed);
      } else if (e.old_size) {
        original = ReadAll(game_root / e.path);
        if (original) original = Unpack(std::move(*original));
      }
      std::optional<Bytes> result;
      if (original && original->size() == e.old_size && Sha1(*original) == e.old_hash) result = Apply(e, *original);
      if (!result) {
        fs::remove(target, error);
        if (!IsDlc(e)) ++skipped;  // a package that isn't installed is fine
      } else if (!WriteAll(target, *result)) {
        failed = true;
      }
      done += e.new_size;
    }
  };
  {
    std::vector<std::jthread> threads;
    for (u32 i = 0; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 4u); ++i) threads.emplace_back(worker);
  }
  if (stop.stop_requested()) {
    message = "Stopped.";
    return false;
  }
  if (failed || !WriteAll(english / "version", std::span(*patch).subspan(4, 20))) {
    message = "Could not write the English files to " + english.string() + ".";
    return false;
  }
  if (skipped)
    message = std::format("Modified game files stay as they are: {}.", skipped.load());
  return true;
}

// The names and descriptions in the achievement list and the unlock message; what is unlocked is kept by ID.
static void TranslateAchievements(rex::xam::IAchievementManager& manager) {
  auto list = manager.ListAchievements();
  for (auto& a : list)
    for (const auto& text : kAchievementTexts)
      if (text.id == a.id) a.label = text.name, a.description = text.unlocked, a.unachieved_description = text.locked;
  if (auto r = manager.RegisterAchievements(list); !r) REXLOG_WARN("english: achievements: {}", r.error().message);
}

rex::Result<void> ApplyLanguage(rex::kernel::TitleRuntime& title) {
  const fs::path game_root = title.GetTitlePaths().game_root.Get(), english = game_root / "English";
  const fs::path content = REX_PATHS().user_root.Get() / "0000000000000000" / "445007F4" / "00000002";
  const bool use_english = Settings().english.Get();
  std::error_code ec;
  if (use_english && HasEnglishPatch() && fs::is_directory(game_root, ec)) {
    std::atomic<u64> done{0}, total{0};
    std::string message;
    BuildEnglish(game_root, content, {}, done, total, message);  // on failure: whatever is there
    if (!message.empty()) REXLOG_WARN("english: {}", message);
  }
  if (!fs::is_directory(english, ec)) return {};
  SelectDlcNames(english, content, use_english);
  if (!use_english) return {};
  TranslateAchievements(title.GetAchievementManager());
  if (auto r = LinkFiles(title.GetFileSystem(), english); !r) return r;
  if (const auto text = ReadAll(english / "Sys" / "exe_text.bin")) PatchStrings(title, *text);
  return {};
}

}  // namespace onechanz
