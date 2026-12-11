#pragma once

#include "chess.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cs {

struct OpeningEntry {
    std::string eco;
    std::string name;
    std::string pgn;
    std::string fen;
    int ply = 0;
    uint64_t hash = 0;
};

struct OpeningMatch {
    std::string eco;
    std::string name;
    std::string pgn;
    bool exact_position = false;
    int matched_ply = 0;
};

class OpeningBook {
public:
    bool load_directory(const std::string& dir_path);
    bool load_embedded();
    size_t count() const { return entries_.size(); }

    std::optional<OpeningEntry> lookup_hash(uint64_t hash) const;
    std::optional<OpeningMatch> detect_for_line(std::string_view start_fen,
                                                const std::vector<Move>& moves,
                                                size_t up_to_ply) const;

    std::vector<OpeningEntry> search(std::string_view query, size_t limit = 80) const;

private:
    std::vector<OpeningEntry> entries_;
    std::unordered_map<uint64_t, size_t> by_hash_;

    void load_tsv_stream(std::istream& in);
};

}  // namespace cs
