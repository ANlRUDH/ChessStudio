#include "archive.hpp"

#include <zlib.h>

#include <sys/stat.h>

#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace cs::archive {

namespace {

uint16_t rd16(const unsigned char* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t rd32(const unsigned char* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
uint64_t rd64(const unsigned char* p) { return uint64_t(rd32(p)) | (uint64_t(rd32(p + 4)) << 32); }

struct ZipEntry {
    std::string name;
    uint16_t method = 0;
    uint32_t crc = 0;
    uint64_t csize = 0;
    uint64_t usize = 0;
    uint64_t local_offset = 0;
};

class File {
public:
    explicit File(const std::string& path) : f_(std::fopen(path.c_str(), "rb")) {}
    ~File() { if (f_) std::fclose(f_); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    bool ok() const { return f_ != nullptr; }
    bool seek(uint64_t off) { return fseeko(f_, static_cast<off_t>(off), SEEK_SET) == 0; }
    bool read(void* buf, size_t n) { return std::fread(buf, 1, n, f_) == n; }
    uint64_t size() {
        if (fseeko(f_, 0, SEEK_END) != 0) return 0;
        off_t s = ftello(f_);
        return s < 0 ? 0 : static_cast<uint64_t>(s);
    }
    FILE* raw() { return f_; }

private:
    FILE* f_;
};

bool read_central_directory(File& f, std::vector<ZipEntry>& out) {
    uint64_t fsize = f.size();
    if (fsize < 22) return false;

    // Locate the End Of Central Directory record (it is followed by at most a 64 KiB comment).
    uint64_t tail_len = std::min<uint64_t>(fsize, 65535 + 22);
    std::vector<unsigned char> tail(static_cast<size_t>(tail_len));
    if (!f.seek(fsize - tail_len) || !f.read(tail.data(), tail.size())) return false;
    long eocd = -1;
    for (long i = static_cast<long>(tail.size()) - 22; i >= 0; --i) {
        if (rd32(&tail[static_cast<size_t>(i)]) == 0x06054b50u) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) return false;
    const unsigned char* e = &tail[static_cast<size_t>(eocd)];
    uint64_t total = rd16(e + 10);
    uint64_t cd_size = rd32(e + 12);
    uint64_t cd_off = rd32(e + 16);

    // ZIP64: the locator sits right before the EOCD record.
    if ((total == 0xFFFF || cd_off == 0xFFFFFFFFu || cd_size == 0xFFFFFFFFu) && eocd >= 20) {
        const unsigned char* loc = e - 20;
        if (rd32(loc) == 0x07064b50u) {
            uint64_t z64_off = rd64(loc + 8);
            unsigned char z[56];
            if (f.seek(z64_off) && f.read(z, sizeof(z)) && rd32(z) == 0x06064b50u) {
                total = rd64(z + 32);
                cd_size = rd64(z + 40);
                cd_off = rd64(z + 48);
            }
        }
    }
    if (cd_off + cd_size > fsize) return false;

    std::vector<unsigned char> cd(static_cast<size_t>(cd_size));
    if (!f.seek(cd_off) || !f.read(cd.data(), cd.size())) return false;

    size_t p = 0;
    for (uint64_t i = 0; i < total && p + 46 <= cd.size(); ++i) {
        const unsigned char* h = &cd[p];
        if (rd32(h) != 0x02014b50u) return false;
        ZipEntry ent;
        ent.method = rd16(h + 10);
        ent.crc = rd32(h + 16);
        ent.csize = rd32(h + 20);
        ent.usize = rd32(h + 24);
        uint16_t name_len = rd16(h + 28);
        uint16_t extra_len = rd16(h + 30);
        uint16_t comment_len = rd16(h + 32);
        ent.local_offset = rd32(h + 42);
        if (p + 46 + name_len + extra_len + comment_len > cd.size()) return false;
        ent.name.assign(reinterpret_cast<const char*>(h + 46), name_len);

        // ZIP64 extended information extra field.
        const unsigned char* x = h + 46 + name_len;
        size_t xp = 0;
        while (xp + 4 <= extra_len) {
            uint16_t id = rd16(x + xp);
            uint16_t sz = rd16(x + xp + 2);
            if (xp + 4 + sz > extra_len) break;
            if (id == 0x0001) {
                const unsigned char* d = x + xp + 4;
                size_t dp = 0;
                if (ent.usize == 0xFFFFFFFFu && dp + 8 <= sz) { ent.usize = rd64(d + dp); dp += 8; }
                if (ent.csize == 0xFFFFFFFFu && dp + 8 <= sz) { ent.csize = rd64(d + dp); dp += 8; }
                if (ent.local_offset == 0xFFFFFFFFu && dp + 8 <= sz) { ent.local_offset = rd64(d + dp); dp += 8; }
            }
            xp += 4 + sz;
        }
        out.push_back(std::move(ent));
        p += 46 + name_len + extra_len + comment_len;
    }
    return true;
}

bool safe_relative(const std::string& name, fs::path& out_rel) {
    if (name.empty() || name[0] == '/' || name.find('\\') != std::string::npos) return false;
    fs::path rel = fs::path(name).lexically_normal();
    if (rel.empty() || rel.is_absolute()) return false;
    for (const auto& part : rel) {
        if (part == "..") return false;
    }
    out_rel = rel;
    return true;
}

bool write_entry(File& f, const ZipEntry& ent, const std::string& dest_file) {
    unsigned char lh[30];
    if (!f.seek(ent.local_offset) || !f.read(lh, sizeof(lh)) || rd32(lh) != 0x04034b50u) return false;
    uint64_t data_off = ent.local_offset + 30 + rd16(lh + 26) + rd16(lh + 28);
    if (!f.seek(data_off)) return false;

    std::error_code ec;
    fs::path dest(dest_file);
    if (dest.has_parent_path()) fs::create_directories(dest.parent_path(), ec);
    std::string tmp = dest_file + ".part";
    FILE* out = std::fopen(tmp.c_str(), "wb");
    if (!out) return false;

    bool ok = true;
    uLong crc = crc32(0L, Z_NULL, 0);
    std::vector<unsigned char> in_buf(1 << 16), out_buf(1 << 16);
    uint64_t remaining = ent.csize;

    if (ent.method == 0) {
        while (ok && remaining > 0) {
            size_t chunk = static_cast<size_t>(std::min<uint64_t>(remaining, in_buf.size()));
            if (!f.read(in_buf.data(), chunk)) { ok = false; break; }
            crc = crc32(crc, in_buf.data(), static_cast<uInt>(chunk));
            if (std::fwrite(in_buf.data(), 1, chunk, out) != chunk) ok = false;
            remaining -= chunk;
        }
    } else if (ent.method == 8) {
        z_stream zs{};
        if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) ok = false;
        int zr = Z_OK;
        while (ok && zr != Z_STREAM_END) {
            if (zs.avail_in == 0) {
                if (remaining == 0) { ok = false; break; }
                size_t chunk = static_cast<size_t>(std::min<uint64_t>(remaining, in_buf.size()));
                if (!f.read(in_buf.data(), chunk)) { ok = false; break; }
                remaining -= chunk;
                zs.next_in = in_buf.data();
                zs.avail_in = static_cast<uInt>(chunk);
            }
            zs.next_out = out_buf.data();
            zs.avail_out = static_cast<uInt>(out_buf.size());
            zr = inflate(&zs, Z_NO_FLUSH);
            if (zr != Z_OK && zr != Z_STREAM_END) { ok = false; break; }
            size_t produced = out_buf.size() - zs.avail_out;
            crc = crc32(crc, out_buf.data(), static_cast<uInt>(produced));
            if (produced > 0 && std::fwrite(out_buf.data(), 1, produced, out) != produced) ok = false;
        }
        inflateEnd(&zs);
    } else {
        ok = false;  // unsupported compression method
    }

    if (std::fclose(out) != 0) ok = false;
    if (ok && crc != ent.crc) ok = false;
    if (!ok) {
        fs::remove(tmp, ec);
        return false;
    }
    fs::remove(dest, ec);
    fs::rename(tmp, dest, ec);
    return !ec;
}

uint64_t parse_tar_number(const char* p, size_t n) {
    if (static_cast<unsigned char>(p[0]) & 0x80) {  // GNU base-256 encoding
        uint64_t v = static_cast<unsigned char>(p[0]) & 0x7f;
        for (size_t i = 1; i < n; ++i) v = (v << 8) | static_cast<unsigned char>(p[i]);
        return v;
    }
    uint64_t v = 0;
    for (size_t i = 0; i < n && p[i]; ++i) {
        if (p[i] >= '0' && p[i] <= '7') v = v * 8 + static_cast<uint64_t>(p[i] - '0');
    }
    return v;
}

std::string tar_field(const char* p, size_t n) {
    size_t len = 0;
    while (len < n && p[len] != '\0') ++len;
    return std::string(p, len);
}

}  // namespace

std::vector<std::string> zip_list(const std::string& zip_path) {
    std::vector<std::string> names;
    File f(zip_path);
    if (!f.ok()) return names;
    std::vector<ZipEntry> entries;
    if (!read_central_directory(f, entries)) return names;
    for (const auto& e : entries) names.push_back(e.name);
    return names;
}

bool zip_extract_entry(const std::string& zip_path, const std::string& entry_name, const std::string& dest_file) {
    File f(zip_path);
    if (!f.ok()) return false;
    std::vector<ZipEntry> entries;
    if (!read_central_directory(f, entries)) return false;
    for (const auto& e : entries) {
        if (e.name == entry_name) return write_entry(f, e, dest_file);
    }
    return false;
}

bool zip_extract_all(const std::string& zip_path, const std::string& dest_dir) {
    File f(zip_path);
    if (!f.ok()) return false;
    std::vector<ZipEntry> entries;
    if (!read_central_directory(f, entries)) return false;
    std::error_code ec;
    fs::create_directories(dest_dir, ec);
    for (const auto& e : entries) {
        fs::path rel;
        if (!safe_relative(e.name, rel)) continue;
        fs::path target = fs::path(dest_dir) / rel;
        if (!e.name.empty() && e.name.back() == '/') {
            fs::create_directories(target, ec);
            continue;
        }
        if (!write_entry(f, e, target.string())) return false;
    }
    return true;
}

bool tar_extract_all(const std::string& tar_path, const std::string& dest_dir) {
    // gzread() transparently reads both gzip-compressed and plain files.
    gzFile gz = gzopen(tar_path.c_str(), "rb");
    if (!gz) return false;
    std::error_code ec;
    fs::create_directories(dest_dir, ec);

    auto read_exact = [&](void* buf, size_t n) -> bool {
        size_t got = 0;
        while (got < n) {
            int r = gzread(gz, static_cast<char*>(buf) + got, static_cast<unsigned>(n - got));
            if (r <= 0) return false;
            got += static_cast<size_t>(r);
        }
        return true;
    };
    auto skip_bytes = [&](uint64_t n) -> bool {
        char junk[4096];
        while (n > 0) {
            size_t chunk = static_cast<size_t>(std::min<uint64_t>(n, sizeof(junk)));
            if (!read_exact(junk, chunk)) return false;
            n -= chunk;
        }
        return true;
    };

    bool ok = true;
    int zero_blocks = 0;
    std::string pending_long_name;
    std::vector<char> data_buf(1 << 16);
    char hdr[512];

    while (true) {
        if (!read_exact(hdr, sizeof(hdr))) {
            ok = (zero_blocks > 0);  // tolerate archives without the second terminator block
            break;
        }
        bool all_zero = true;
        for (char c : hdr) {
            if (c != 0) { all_zero = false; break; }
        }
        if (all_zero) {
            if (++zero_blocks >= 2) break;
            continue;
        }
        zero_blocks = 0;

        std::string name = tar_field(hdr, 100);
        std::string prefix = tar_field(hdr + 345, 155);
        if (std::memcmp(hdr + 257, "ustar", 5) == 0 && !prefix.empty()) name = prefix + "/" + name;
        char type = hdr[156];
        uint64_t size = parse_tar_number(hdr + 124, 12);
        uint32_t mode = static_cast<uint32_t>(parse_tar_number(hdr + 100, 8));
        uint64_t padded = (size + 511) / 512 * 512;

        if (type == 'L' || type == 'x' || type == 'g') {
            std::string meta(static_cast<size_t>(size), '\0');
            if (!read_exact(meta.data(), meta.size()) || !skip_bytes(padded - size)) { ok = false; break; }
            if (type == 'L') {
                pending_long_name = tar_field(meta.data(), meta.size());
            } else if (type == 'x') {
                // pax records: "<len> path=<value>\n"
                size_t pos = meta.find(" path=");
                if (pos != std::string::npos) {
                    size_t end = meta.find('\n', pos);
                    pending_long_name = meta.substr(pos + 6, end == std::string::npos ? std::string::npos : end - pos - 6);
                }
            }
            continue;
        }
        if (!pending_long_name.empty()) {
            name = pending_long_name;
            pending_long_name.clear();
        }

        fs::path rel;
        bool safe = safe_relative(name, rel);
        if (type == '5') {
            if (safe) fs::create_directories(fs::path(dest_dir) / rel, ec);
            if (!skip_bytes(padded)) { ok = false; break; }
            continue;
        }
        if ((type != '0' && type != '\0' && type != '7') || !safe) {
            if (!skip_bytes(padded)) { ok = false; break; }  // links, devices, unsafe paths
            continue;
        }

        fs::path target = fs::path(dest_dir) / rel;
        fs::create_directories(target.parent_path(), ec);
        FILE* out = std::fopen(target.string().c_str(), "wb");
        if (!out) { ok = false; break; }
        uint64_t remaining = size;
        while (remaining > 0) {
            size_t chunk = static_cast<size_t>(std::min<uint64_t>(remaining, data_buf.size()));
            if (!read_exact(data_buf.data(), chunk) || std::fwrite(data_buf.data(), 1, chunk, out) != chunk) {
                ok = false;
                break;
            }
            remaining -= chunk;
        }
        std::fclose(out);
        if (!ok || !skip_bytes(padded - size)) { ok = false; break; }
        if (mode & 0111) ::chmod(target.string().c_str(), 0755);
    }
    gzclose(gz);
    return ok;
}

}  // namespace cs::archive
