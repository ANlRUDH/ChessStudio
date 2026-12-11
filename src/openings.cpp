#include "openings.hpp"
#include "embedded.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace cs {

namespace {

bool icontains(std::string_view hay, std::string_view needle) {
    if (needle.empty()) return true;
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
                          [](char a, char b) {
                              return std::tolower(static_cast<unsigned char>(a)) ==
                                     std::tolower(static_cast<unsigned char>(b));
                          });
    return it != hay.end();
}

}  // namespace

void OpeningBook::load_tsv_stream(std::istream& in) {
    std::string line;
    bool header = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (header) {
            header = false;
            if (line.rfind("eco\t", 0) == 0) continue;
        }
        size_t t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        size_t t2 = line.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;

        OpeningEntry e;
        e.eco = line.substr(0, t1);
        e.name = line.substr(t1 + 1, t2 - t1 - 1);
        e.pgn = line.substr(t2 + 1);

        ParsedPgn parsed = parse_pgn(e.pgn);
        if (parsed.moves.empty()) continue;

        Board b;
        for (const auto& m : parsed.moves) b.make_move(m);
        e.ply = static_cast<int>(parsed.moves.size());
        e.hash = b.hash();
        e.fen = b.to_fen();

        size_t idx = entries_.size();
        entries_.push_back(std::move(e));
        by_hash_.try_emplace(entries_.back().hash, idx);
    }
}

bool OpeningBook::load_directory(const std::string& dir_path) {
    entries_.clear();
    by_hash_.clear();

    std::error_code ec;
    if (!fs::exists(dir_path, ec)) return false;

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(dir_path, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".tsv") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    for (const auto& file : files) {
        std::ifstream in(file);
        if (in) load_tsv_stream(in);
    }
    return !entries_.empty();
}

bool OpeningBook::load_embedded() {
    entries_.clear();
    by_hash_.clear();
    for (int id : {RES_OPENINGS_A, RES_OPENINGS_B, RES_OPENINGS_C, RES_OPENINGS_D, RES_OPENINGS_E}) {
        std::string_view sv = get_embedded_resource(id);
        if (sv.empty()) continue;
        std::istringstream iss{std::string(sv)};
        load_tsv_stream(iss);
    }
    return !entries_.empty();
}

std::optional<OpeningEntry> OpeningBook::lookup_hash(uint64_t hash) const {
    auto it = by_hash_.find(hash);
    if (it == by_hash_.end()) return std::nullopt;
    return entries_[it->second];
}

std::optional<OpeningMatch> OpeningBook::detect_for_line(std::string_view start_fen,
                                                         const std::vector<Move>& moves,
                                                         size_t up_to_ply) const {
    Board b;
    if (!b.from_fen(start_fen)) return std::nullopt;

    std::optional<OpeningMatch> best;
    size_t limit = std::min(up_to_ply, moves.size());
    if (auto cur = lookup_hash(b.hash())) {
        best = OpeningMatch{cur->eco, cur->name, cur->pgn, limit == 0, 0};
    }

    for (size_t i = 0; i < limit; ++i) {
        b.make_move(moves[i]);
        if (auto cur = lookup_hash(b.hash())) {
            best = OpeningMatch{cur->eco, cur->name, cur->pgn, (i + 1 == limit), static_cast<int>(i + 1)};
        }
    }
    return best;
}

std::vector<OpeningEntry> OpeningBook::search(std::string_view query, size_t limit) const {
    std::vector<OpeningEntry> out;
    out.reserve(std::min<size_t>(limit, 128));
    for (const auto& e : entries_) {
        if (query.empty() || icontains(e.name, query) || icontains(e.eco, query) || icontains(e.pgn, query)) {
            out.push_back(e);
            if (out.size() >= limit) break;
        }
    }
    return out;
}

}  // namespace cs
