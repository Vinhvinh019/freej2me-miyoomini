#ifndef ZIP_UTILS_H
#define ZIP_UTILS_H

#include <string>
#include <vector>
#include <cstring>
#include <cstdio>
#include <cstdint>
#include <algorithm>

struct MidletInfo {
    std::string name;
    std::string version;
};

// ============================================================================
// Tiny Inflate (tinf) implementation (RFC 1951 Deflate decompression)
// Public Domain / zlib license by Joergen Ibsen
// ============================================================================
namespace ZipInternal {

struct TinfTree {
    uint16_t table[16];
    uint16_t trans[288];
};

struct TinfData {
    const uint8_t *source;
    uint32_t tag;
    int bitcount;
    uint8_t *dest;
    uint32_t destLen;
    TinfTree ltree;
    TinfTree dtree;
};

static inline uint32_t tinf_getbits(TinfData *d, int num) {
    while (d->bitcount < num) {
        uint32_t byte = *d->source++;
        d->tag |= (byte << d->bitcount);
        d->bitcount += 8;
    }
    uint32_t bits = d->tag & ((1U << num) - 1);
    d->tag >>= num;
    d->bitcount -= num;
    return bits;
}

static inline void tinf_build_tree(TinfTree *t, const uint8_t *lengths, unsigned int num) {
    uint16_t count[16] = {0};
    uint16_t offs[16];
    for (unsigned int i = 0; i < num; ++i) {
        if (lengths[i] < 16) count[lengths[i]]++;
    }
    count[0] = 0;
    offs[1] = 0;
    for (unsigned int i = 1; i < 15; ++i) {
        offs[i + 1] = offs[i] + count[i];
    }
    for (unsigned int i = 0; i < num; ++i) {
        if (lengths[i] > 0 && lengths[i] < 16) {
            t->trans[offs[lengths[i]]++] = (uint16_t)i;
        }
    }
    for (unsigned int i = 0; i < 16; ++i) {
        t->table[i] = offs[i];
    }
}

static inline int tinf_decode_symbol(TinfData *d, const TinfTree *t) {
    while (d->bitcount < 16) {
        uint32_t byte = *d->source++;
        d->tag |= (byte << d->bitcount);
        d->bitcount += 8;
    }
    uint32_t cur = 0;
    for (int len = 1; len <= 15; ++len) {
        cur |= (d->tag & 1);
        d->tag >>= 1;
        d->bitcount--;
        if (t->table[len] > 0) {
            int count = t->table[len] - t->table[len - 1];
            if (cur < (uint32_t)count) {
                return t->trans[t->table[len - 1] + cur];
            }
            cur -= count;
        }
        cur <<= 1;
    }
    return -1;
}

static inline int tinf_uncompress_block(TinfData *d) {
    static const uint16_t length_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const uint8_t length_extra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t dist_base[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static const uint8_t dist_extra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };

    while (1) {
        int sym = tinf_decode_symbol(d, &d->ltree);
        if (sym < 0 || sym > 285) return -1;
        if (sym < 256) {
            *d->dest++ = (uint8_t)sym;
        } else if (sym == 256) {
            return 0; // End of block
        } else {
            sym -= 257;
            int length = length_base[sym] + tinf_getbits(d, length_extra[sym]);
            int dist_sym = tinf_decode_symbol(d, &d->dtree);
            if (dist_sym < 0 || dist_sym > 29) return -1;
            int dist = dist_base[dist_sym] + tinf_getbits(d, dist_extra[dist_sym]);
            const uint8_t *src = d->dest - dist;
            while (length--) {
                *d->dest++ = *src++;
            }
        }
    }
}

static inline int tinf_inflate(uint8_t *dest, uint32_t *destLen, const uint8_t *source) {
    TinfData d;
    d.source = source;
    d.tag = 0;
    d.bitcount = 0;
    d.dest = dest;
    d.destLen = *destLen;

    int bfinal;
    do {
        bfinal = tinf_getbits(&d, 1);
        int btype = tinf_getbits(&d, 2);

        if (btype == 0) { // Stored block
            d.tag >>= (d.bitcount & 7);
            d.bitcount -= (d.bitcount & 7);
            uint32_t len = tinf_getbits(&d, 16);
            tinf_getbits(&d, 16); // nlen
            while (len--) {
                *d.dest++ = (uint8_t)tinf_getbits(&d, 8);
            }
        } else if (btype == 1) { // Fixed Huffman
            uint8_t lengths[288];
            for (int i = 0; i <= 143; ++i) lengths[i] = 8;
            for (int i = 144; i <= 255; ++i) lengths[i] = 9;
            for (int i = 256; i <= 279; ++i) lengths[i] = 7;
            for (int i = 280; i <= 287; ++i) lengths[i] = 8;
            tinf_build_tree(&d.ltree, lengths, 288);
            for (int i = 0; i < 32; ++i) lengths[i] = 5;
            tinf_build_tree(&d.dtree, lengths, 32);
            if (tinf_uncompress_block(&d) < 0) return -1;
        } else if (btype == 2) { // Dynamic Huffman
            static const uint8_t clcidx[19] = {
                16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
            };
            int hlit = tinf_getbits(&d, 5) + 257;
            int hdist = tinf_getbits(&d, 5) + 1;
            int hclen = tinf_getbits(&d, 4) + 4;
            uint8_t lengths[288 + 32] = {0};
            for (int i = 0; i < hclen; ++i) {
                lengths[clcidx[i]] = (uint8_t)tinf_getbits(&d, 3);
            }
            TinfTree ctree;
            tinf_build_tree(&ctree, lengths, 19);
            int num = 0;
            while (num < hlit + hdist) {
                int sym = tinf_decode_symbol(&d, &ctree);
                if (sym < 16) {
                    lengths[num++] = (uint8_t)sym;
                } else if (sym == 16) {
                    uint8_t prev = lengths[num - 1];
                    int rep = tinf_getbits(&d, 2) + 3;
                    while (rep--) lengths[num++] = prev;
                } else if (sym == 17) {
                    int rep = tinf_getbits(&d, 3) + 3;
                    while (rep--) lengths[num++] = 0;
                } else if (sym == 18) {
                    int rep = tinf_getbits(&d, 7) + 11;
                    while (rep--) lengths[num++] = 0;
                } else {
                    return -1;
                }
            }
            tinf_build_tree(&d.ltree, lengths, hlit);
            tinf_build_tree(&d.dtree, lengths + hlit, hdist);
            if (tinf_uncompress_block(&d) < 0) return -1;
        } else {
            return -1;
        }
    } while (!bfinal);

    *destLen = (uint32_t)(d.dest - dest);
    return 0;
}

} // namespace ZipInternal

// ============================================================================
// JAR Manifest Parser & Filename Sanitizer
// ============================================================================

static inline std::string sanitize_filename(const std::string& name) {
    if (name.empty()) return "";
    std::string s = name;
    
    // Trim leading/trailing quotes
    if (s.front() == '"' && s.back() == '"' && s.length() > 1) {
        s = s.substr(1, s.length() - 2);
    }
    
    // Replace forbidden characters for FAT32 / Linux
    for (size_t i = 0; i < s.length(); i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 32 || c == '\\' || c == '/' || c == ':' || c == '*' || 
            c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            s[i] = '_';
        }
    }
    
    // Trim leading/trailing spaces and dots
    size_t start = s.find_first_not_of(" \t\r\n.");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n.");
    return s.substr(start, end - start + 1);
}

static inline bool parse_manifest_content(const char* data, size_t size, MidletInfo& info) {
    if (!data || size == 0) return false;

    std::vector<std::string> lines;
    std::string current_line;
    
    for (size_t i = 0; i < size; i++) {
        char c = data[i];
        if (c == '\r') continue;
        if (c == '\n') {
            if (!current_line.empty()) {
                if (current_line[0] == ' ' && !lines.empty()) {
                    lines.back() += current_line.substr(1);
                } else {
                    lines.push_back(current_line);
                }
                current_line.clear();
            }
        } else {
            current_line += c;
        }
    }
    if (!current_line.empty()) {
        if (current_line[0] == ' ' && !lines.empty()) {
            lines.back() += current_line.substr(1);
        } else {
            lines.push_back(current_line);
        }
    }

    std::string midlet_name = "";
    std::string midlet_1_name = "";
    std::string midlet_version = "";

    for (const auto& line : lines) {
        size_t colon = line.find(':');
        if (colon != std::string::npos && colon > 0) {
            std::string key = line.substr(0, colon);
            std::string val = line.substr(colon + 1);
            
            // Trim key and val
            size_t k_start = key.find_first_not_of(" \t");
            size_t k_end = key.find_last_not_of(" \t");
            if (k_start != std::string::npos) key = key.substr(k_start, k_end - k_start + 1);
            
            size_t v_start = val.find_first_not_of(" \t");
            size_t v_end = val.find_last_not_of(" \t");
            if (v_start != std::string::npos) val = val.substr(v_start, v_end - v_start + 1);
            else val = "";

            std::string lower_key = key;
            std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);

            if (lower_key == "midlet-name") {
                midlet_name = val;
            } else if (lower_key == "midlet-1") {
                size_t comma = val.find(',');
                if (comma != std::string::npos) {
                    midlet_1_name = val.substr(0, comma);
                } else {
                    midlet_1_name = val;
                }
                size_t m1_start = midlet_1_name.find_first_not_of(" \t");
                size_t m1_end = midlet_1_name.find_last_not_of(" \t");
                if (m1_start != std::string::npos) midlet_1_name = midlet_1_name.substr(m1_start, m1_end - m1_start + 1);
            } else if (lower_key == "midlet-version") {
                midlet_version = val;
            }
        }
    }

    if (!midlet_name.empty()) {
        info.name = sanitize_filename(midlet_name);
    } else if (!midlet_1_name.empty()) {
        info.name = sanitize_filename(midlet_1_name);
    }

    if (!midlet_version.empty()) {
        info.version = sanitize_filename(midlet_version);
    }

    return !info.name.empty();
}

static inline bool extract_midlet_info_from_jar(const std::string& jar_path, MidletInfo& info) {
    FILE* fp = fopen(jar_path.c_str(), "rb");
    if (!fp) return false;

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    if (file_size < 22) {
        fclose(fp);
        return false;
    }

    // 1. Find End of Central Directory (EOCD)
    long search_len = std::min(file_size, 65536L + 22L);
    long search_start = file_size - search_len;
    fseek(fp, search_start, SEEK_SET);

    std::vector<uint8_t> buffer(search_len);
    if (fread(buffer.data(), 1, search_len, fp) != (size_t)search_len) {
        fclose(fp);
        return false;
    }

    long eocd_pos = -1;
    for (long i = search_len - 22; i >= 0; i--) {
        if (buffer[i] == 0x50 && buffer[i + 1] == 0x4b && buffer[i + 2] == 0x05 && buffer[i + 3] == 0x06) {
            eocd_pos = search_start + i;
            break;
        }
    }

    if (eocd_pos < 0) {
        fclose(fp);
        return false;
    }

    fseek(fp, eocd_pos + 10, SEEK_SET);
    uint16_t total_entries = 0;
    uint32_t cd_size = 0;
    uint32_t cd_offset = 0;
    if (fread(&total_entries, 2, 1, fp) != 1) { fclose(fp); return false; }
    if (fread(&cd_size, 4, 1, fp) != 1) { fclose(fp); return false; }
    if (fread(&cd_offset, 4, 1, fp) != 1) { fclose(fp); return false; }

    // 2. Read Central Directory
    fseek(fp, cd_offset, SEEK_SET);
    std::vector<uint8_t> cd_data(cd_size);
    if (fread(cd_data.data(), 1, cd_size, fp) != cd_size) {
        fclose(fp);
        return false;
    }

    size_t cd_ptr = 0;
    for (uint16_t entry_idx = 0; entry_idx < total_entries && cd_ptr + 46 <= cd_size; entry_idx++) {
        if (cd_data[cd_ptr] != 0x50 || cd_data[cd_ptr + 1] != 0x4b || cd_data[cd_ptr + 2] != 0x01 || cd_data[cd_ptr + 3] != 0x02) {
            break;
        }

        uint16_t comp_method = cd_data[cd_ptr + 10] | (cd_data[cd_ptr + 11] << 8);
        uint32_t comp_size = cd_data[cd_ptr + 20] | (cd_data[cd_ptr + 21] << 8) | (cd_data[cd_ptr + 22] << 16) | (cd_data[cd_ptr + 23] << 24);
        uint32_t uncomp_size = cd_data[cd_ptr + 24] | (cd_data[cd_ptr + 25] << 8) | (cd_data[cd_ptr + 26] << 16) | (cd_data[cd_ptr + 27] << 24);
        uint16_t filename_len = cd_data[cd_ptr + 28] | (cd_data[cd_ptr + 29] << 8);
        uint16_t extra_len = cd_data[cd_ptr + 30] | (cd_data[cd_ptr + 31] << 8);
        uint16_t comment_len = cd_data[cd_ptr + 32] | (cd_data[cd_ptr + 33] << 8);
        uint32_t local_header_offset = cd_data[cd_ptr + 42] | (cd_data[cd_ptr + 43] << 8) | (cd_data[cd_ptr + 44] << 16) | (cd_data[cd_ptr + 45] << 24);

        if (cd_ptr + 46 + filename_len > cd_size) break;

        std::string entry_name((const char*)&cd_data[cd_ptr + 46], filename_len);
        std::string lower_entry_name = entry_name;
        std::transform(lower_entry_name.begin(), lower_entry_name.end(), lower_entry_name.begin(), ::tolower);

        if (lower_entry_name == "meta-inf/manifest.mf") {
            // Read local file header to find data offset
            fseek(fp, local_header_offset, SEEK_SET);
            uint8_t local_hdr[30];
            if (fread(local_hdr, 1, 30, fp) != 30) { fclose(fp); return false; }
            if (local_hdr[0] != 0x50 || local_hdr[1] != 0x4b || local_hdr[2] != 0x03 || local_hdr[3] != 0x04) {
                fclose(fp);
                return false;
            }
            uint16_t loc_filename_len = local_hdr[26] | (local_hdr[27] << 8);
            uint16_t loc_extra_len = local_hdr[28] | (local_hdr[29] << 8);
            long data_offset = local_header_offset + 30 + loc_filename_len + loc_extra_len;

            fseek(fp, data_offset, SEEK_SET);
            std::vector<uint8_t> comp_buffer(comp_size);
            if (fread(comp_buffer.data(), 1, comp_size, fp) != comp_size) {
                fclose(fp);
                return false;
            }
            fclose(fp);

            if (comp_method == 0) { // STORED
                return parse_manifest_content((const char*)comp_buffer.data(), comp_size, info);
            } else if (comp_method == 8) { // DEFLATED
                std::vector<uint8_t> uncomp_buffer(uncomp_size + 1);
                uint32_t actual_uncomp_size = uncomp_size;
                if (ZipInternal::tinf_inflate(uncomp_buffer.data(), &actual_uncomp_size, comp_buffer.data()) == 0) {
                    uncomp_buffer[actual_uncomp_size] = '\0';
                    return parse_manifest_content((const char*)uncomp_buffer.data(), actual_uncomp_size, info);
                }
            }
            return false;
        }

        cd_ptr += 46 + filename_len + extra_len + comment_len;
    }

    fclose(fp);
    return false;
}

#endif // ZIP_UTILS_H
