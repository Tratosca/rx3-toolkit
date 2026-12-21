/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_NOW_PLAYING_ANALYSIS_H
#define RX3_NOW_PLAYING_ANALYSIS_H

#include "../core/api/rx3_memory_api.h"

#define NOW_PLAYING_ANALYSIS_PATH_MAX 1024u
#define NOW_PLAYING_ANALYSIS_MAX_PHRASES 128u
#define NOW_PLAYING_ANALYSIS_MAX_BEATS 65535u
#define NOW_PLAYING_ANALYSIS_MAX_FILE (32u * 1024u * 1024u)
#define NOW_PLAYING_ANALYSIS_ENTRY_SIZE 24u
#define NOW_PLAYING_ANALYSIS_TAG_HEADER_SIZE 32u

struct now_playing_phrase
{
    uint16_t index;
    uint16_t beat;
    uint16_t kind;
    uint16_t beat2;
    uint16_t beat3;
    uint16_t beat4;
    uint16_t fill_beat;
    uint8_t variant;
};

struct now_playing_phrase_map
{
    uint32_t track_id;
    uint32_t load_id;
    uint16_t mood;
    uint16_t end_beat;
    uint16_t count;
    uint8_t bank;
    struct now_playing_phrase phrases[NOW_PLAYING_ANALYSIS_MAX_PHRASES];
    uint32_t *beat_times_ms;
    uint32_t beat_count;
    unsigned long beat_grid_bytes;
};

enum now_playing_analysis_result
{
    NOW_PLAYING_ANALYSIS_OK,
    NOW_PLAYING_ANALYSIS_INVALID_TRACK_PATH,
    NOW_PLAYING_ANALYSIS_EXPORT_NOT_FOUND,
    NOW_PLAYING_ANALYSIS_TRACK_NOT_FOUND,
    NOW_PLAYING_ANALYSIS_UNSUPPORTED_PATH,
    NOW_PLAYING_ANALYSIS_EXT_NOT_FOUND,
    NOW_PLAYING_ANALYSIS_EXT_INVALID
};

struct now_playing_pdb_text
{
    const uint8_t *bytes;
    size_t length;
    uint8_t encoding;
};

static uint16_t now_playing_be16(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] << 8u | bytes[1]);
}

static uint32_t now_playing_be32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] << 24u | (uint32_t)bytes[1] << 16u |
           (uint32_t)bytes[2] << 8u | bytes[3];
}

static uint16_t now_playing_le16(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[1] << 8u | bytes[0]);
}

static uint32_t now_playing_le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[3] << 24u | (uint32_t)bytes[2] << 16u |
           (uint32_t)bytes[1] << 8u | bytes[0];
}

static int now_playing_read_exact(int fd, void *buffer, size_t length)
{
    uint8_t *bytes = buffer;
    while (length)
    {
        ssize_t count = read(fd, bytes, length);
        if (count <= 0)
            return 0;
        bytes += (size_t)count;
        length -= (size_t)count;
    }
    return 1;
}

static unsigned int now_playing_utf8_next(const char *text, size_t length,
                                          size_t *position, uint32_t *point)
{
    if (*position >= length)
        return 0;

    const uint8_t *bytes = (const uint8_t *)text;
    uint8_t first = bytes[(*position)++];
    if (first < 0x80u)
    {
        *point = first;
        return 1;
    }

    unsigned int extra;
    uint32_t value;
    if ((first & 0xe0u) == 0xc0u)
    {
        extra = 1u;
        value = first & 0x1fu;
        if (value < 2u)
            return 0;
    }
    else if ((first & 0xf0u) == 0xe0u)
    {
        extra = 2u;
        value = first & 0x0fu;
    }
    else if ((first & 0xf8u) == 0xf0u)
    {
        extra = 3u;
        value = first & 0x07u;
    }
    else
    {
        return 0;
    }

    if (length - *position < extra)
        return 0;
    for (unsigned int i = 0; i < extra; i++)
    {
        uint8_t next = bytes[(*position)++];
        if ((next & 0xc0u) != 0x80u)
            return 0;
        value = (value << 6u) | (next & 0x3fu);
    }
    if ((extra == 2u && value < 0x800u) ||
        (extra == 3u && value < 0x10000u) ||
        value > 0x10ffffu || (value >= 0xd800u && value <= 0xdfffu))
        return 0;
    *point = value;
    return 1;
}

static int now_playing_pdb_text_at(const uint8_t *page, size_t page_size,
                                   size_t position,
                                   struct now_playing_pdb_text *text)
{
    if (position >= page_size)
        return 0;

    uint8_t kind = page[position];
    if (kind == 0x40u || kind == 0x90u)
    {
        if (page_size - position < 4u)
            return 0;
        uint16_t length = now_playing_le16(page + position + 1u);
        if (length < 4u || length > page_size - position)
            return 0;
        text->bytes = page + position + 4u;
        text->length = length - 4u;
        text->encoding = kind;
    }
    else
    {
        size_t length = kind >> 1u;
        if (length < 1u || length > page_size - position)
            return 0;
        text->bytes = page + position + 1u;
        text->length = length - 1u;
        text->encoding = 0u;
    }

    if (text->encoding == 0x90u)
    {
        if (text->length & 1u)
            return 0;
        if (text->length >= 2u && !text->bytes[text->length - 1u] &&
            !text->bytes[text->length - 2u])
            text->length -= 2u;
    }
    else if (text->length && !text->bytes[text->length - 1u])
    {
        text->length--;
    }
    return 1;
}

static int now_playing_pdb_text_point(const struct now_playing_pdb_text *text,
                                      size_t *position, uint32_t *point)
{
    if (*position >= text->length)
        return 0;
    if (text->encoding == 0x90u)
    {
        uint16_t first = now_playing_le16(text->bytes + *position);
        *position += 2u;
        if (first >= 0xd800u && first <= 0xdbffu)
        {
            if (text->length - *position < 2u)
                return 0;
            uint16_t second = now_playing_le16(text->bytes + *position);
            if (second < 0xdc00u || second > 0xdfffu)
                return 0;
            *position += 2u;
            *point = 0x10000u + (((uint32_t)first - 0xd800u) << 10u) +
                     ((uint32_t)second - 0xdc00u);
            return 1;
        }
        if (first >= 0xdc00u && first <= 0xdfffu)
            return 0;
        *point = first;
        return 1;
    }
    *point = text->bytes[(*position)++];
    return 1;
}

static uint32_t now_playing_fold_path_point(uint32_t point)
{
    if (point == '\\')
        return '/';
    if (point >= 'A' && point <= 'Z')
        return point + ('a' - 'A');
    return point;
}

static int now_playing_pdb_text_matches(const struct now_playing_pdb_text *text,
                                        const char *path, size_t path_length)
{
    size_t text_position = 0;
    size_t path_position = 0;
    while (text_position < text->length && path_position < path_length)
    {
        uint32_t left, right;
        if (!now_playing_pdb_text_point(text, &text_position, &left) ||
            !now_playing_utf8_next(path, path_length, &path_position, &right))
            return 0;
        if (now_playing_fold_path_point(left) != now_playing_fold_path_point(right))
            return 0;
    }
    return text_position == text->length && path_position == path_length;
}

static int now_playing_pdb_text_copy(const struct now_playing_pdb_text *text,
                                     char *output, size_t capacity)
{
    size_t source = 0;
    size_t target = 0;
    while (source < text->length)
    {
        uint32_t point;
        if (!now_playing_pdb_text_point(text, &source, &point) || !point)
            return 0;
        uint8_t encoded[4];
        size_t count;
        if (point < 0x80u)
        {
            encoded[0] = (uint8_t)point;
            count = 1u;
        }
        else if (point < 0x800u)
        {
            encoded[0] = (uint8_t)(0xc0u | (point >> 6u));
            encoded[1] = (uint8_t)(0x80u | (point & 0x3fu));
            count = 2u;
        }
        else if (point < 0x10000u)
        {
            encoded[0] = (uint8_t)(0xe0u | (point >> 12u));
            encoded[1] = (uint8_t)(0x80u | ((point >> 6u) & 0x3fu));
            encoded[2] = (uint8_t)(0x80u | (point & 0x3fu));
            count = 3u;
        }
        else
        {
            encoded[0] = (uint8_t)(0xf0u | (point >> 18u));
            encoded[1] = (uint8_t)(0x80u | ((point >> 12u) & 0x3fu));
            encoded[2] = (uint8_t)(0x80u | ((point >> 6u) & 0x3fu));
            encoded[3] = (uint8_t)(0x80u | (point & 0x3fu));
            count = 4u;
        }
        if (target + count >= capacity)
            return 0;
        memcpy(output + target, encoded, count);
        target += count;
    }
    if (!capacity)
        return 0;
    output[target] = '\0';
    return 1;
}

static int now_playing_pdb_row_text(const uint8_t *page, size_t page_size,
                                    size_t row, unsigned int string_index,
                                    struct now_playing_pdb_text *text)
{
    const size_t fixed_size = 94u;
    const size_t string_count = 21u;
    if (string_index >= string_count ||
        row > page_size || page_size - row < fixed_size + string_count * 2u)
        return 0;
    uint16_t offset = now_playing_le16(page + row + fixed_size + string_index * 2u);
    if (!offset || offset > page_size - row)
        return 0;
    return now_playing_pdb_text_at(page, page_size, row + offset, text);
}

static int now_playing_path_length(const char *path, size_t *length)
{
    size_t count = 0;
    while (count < NOW_PLAYING_ANALYSIS_PATH_MAX && path[count])
        count++;
    if (!count || count >= NOW_PLAYING_ANALYSIS_PATH_MAX)
        return 0;
    *length = count;
    return 1;
}

static int now_playing_find_export(const char *track_path, size_t path_length,
                                   char *root, size_t root_capacity, int *pdb_fd)
{
    size_t directory = path_length;
    while (directory && track_path[directory - 1u] != '/')
        directory--;
    if (!directory)
        return 0;
    directory--;
    if (!directory)
        directory = 1u;

    while (directory)
    {
        size_t root_length = directory;
        while (root_length > 1u && track_path[root_length - 1u] == '/')
            root_length--;
        if (root_length + 32u < root_capacity)
        {
            char candidate[NOW_PLAYING_ANALYSIS_PATH_MAX + 32u];
            memcpy(candidate, track_path, root_length);
            size_t used = root_length;
            if (used > 1u && candidate[used - 1u] == '/')
                used--;
            static const char suffix[] = "/PIONEER/rekordbox/export.pdb";
            memcpy(candidate + used, suffix, sizeof(suffix));
            int fd = open(candidate, O_RDONLY);
            if (fd >= 0)
            {
                memcpy(root, track_path, root_length);
                root[root_length] = '\0';
                *pdb_fd = fd;
                return 1;
            }
        }
        if (directory <= 1u)
            break;
        size_t previous = directory;
        while (previous && track_path[previous - 1u] != '/')
            previous--;
        if (!previous)
            break;
        directory = previous == 1u ? 1u : previous - 1u;
    }
    return 0;
}

static int now_playing_pdb_find_analysis(int fd, const char *track_path,
                                         size_t path_length, const char *root,
                                         char *analysis_path, size_t capacity,
                                         uint32_t *track_id)
{
    uint8_t header[28u + 64u * 16u];
    off_t file_size = lseek(fd, 0, SEEK_END);
    if (file_size < 28 || lseek(fd, 0, SEEK_SET) != 0 ||
        !now_playing_read_exact(fd, header, 28u) ||
        now_playing_le32(header) != 0u)
        return 0;

    uint32_t page_size = now_playing_le32(header + 4u);
    uint32_t table_count = now_playing_le32(header + 8u);
    if (page_size < 512u || page_size > 65536u || table_count > 64u ||
        (uint64_t)28u + (uint64_t)table_count * 16u > (uint64_t)file_size ||
        lseek(fd, 0, SEEK_SET) != 0 ||
        !now_playing_read_exact(fd, header, 28u + table_count * 16u))
        return 0;

    uint32_t first_page = 0u, last_page = 0u;
    int found_table = 0;
    for (uint32_t i = 0; i < table_count; i++)
    {
        const uint8_t *entry = header + 28u + i * 16u;
        if (now_playing_le32(entry) == 0u)
        {
            first_page = now_playing_le32(entry + 8u);
            last_page = now_playing_le32(entry + 12u);
            found_table = 1;
            break;
        }
    }
    if (!found_table)
        return 0;

    void *memory = mmap(0, page_size, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED)
        return 0;
    uint8_t *page = memory;
    uint32_t page_count = (uint32_t)file_size / page_size;
    uint32_t page_index = first_page;
    int matches = 0;
    for (uint32_t step = 0; step < page_count; step++)
    {
        uint64_t offset = (uint64_t)page_index * page_size;
        if (offset + page_size > (uint64_t)file_size ||
            lseek(fd, (off_t)offset, SEEK_SET) != (off_t)offset ||
            !now_playing_read_exact(fd, page, page_size))
            break;

        uint32_t next_page = now_playing_le32(page + 12u);
        uint32_t row_count = (uint32_t)page[24u] |
                             (uint32_t)page[25u] << 8u |
                             (uint32_t)page[26u] << 16u;
        row_count &= 0x1fffu;
        if (now_playing_le32(page + 8u) == 0u &&
            !(page[27u] & 0x40u) && row_count)
        {
            uint32_t groups = (row_count - 1u) / 16u + 1u;
            for (uint32_t group = 0; group < groups; group++)
            {
                size_t index_bytes = (size_t)group * 36u;
                if (index_bytes > page_size || page_size - index_bytes < 36u)
                    break;
                size_t base = page_size - index_bytes;
                uint16_t present = now_playing_le16(page + base - 4u);
                uint32_t remaining = row_count - group * 16u;
                if (remaining > 16u)
                    remaining = 16u;
                for (uint32_t slot = 0; slot < remaining; slot++)
                {
                    if (!((present >> slot) & 1u))
                        continue;
                    size_t row = 40u + now_playing_le16(page + base - 6u - 2u * slot);
                    struct now_playing_pdb_text file_text;
                    if (row >= page_size ||
                        !now_playing_pdb_row_text(page, page_size, row, 20u, &file_text) ||
                        !now_playing_pdb_text_matches(&file_text, track_path, path_length))
                        continue;

                    struct now_playing_pdb_text analysis_text;
                    char candidate[NOW_PLAYING_ANALYSIS_PATH_MAX];
                    if (!now_playing_pdb_row_text(page, page_size, row, 14u, &analysis_text) ||
                        !now_playing_pdb_text_copy(&analysis_text, candidate, sizeof(candidate)))
                        continue;
                    size_t analysis_length = 0;
                    if (!now_playing_path_length(candidate, &analysis_length))
                        continue;
                    if (candidate[0] != '/')
                        continue;
                    int invalid_path = 0;
                    for (size_t i = 0; i < analysis_length; i++)
                    {
                        if (candidate[i] == ':' ||
                            (candidate[i] == '.' &&
                             (i == 0u || candidate[i - 1u] == '/' ||
                              i + 1u == analysis_length || candidate[i + 1u] == '/')))
                            invalid_path = 1;
                    }
                    if (invalid_path)
                        continue;
                    size_t root_length = 0;
                    if (!now_playing_path_length(root, &root_length) ||
                        root_length + analysis_length + 1u > capacity)
                        continue;
                    if (matches)
                    {
                        matches++;
                        break;
                    }
                    memcpy(analysis_path, root, root_length);
                    size_t prefix = root_length;
                    if (prefix == 1u && analysis_path[0] == '/')
                    {
                        memcpy(analysis_path + prefix, candidate + 1u, analysis_length);
                        prefix += analysis_length - 1u;
                    }
                    else
                    {
                        memcpy(analysis_path + prefix, candidate, analysis_length);
                        prefix += analysis_length;
                    }
                    analysis_path[prefix] = '\0';
                    *track_id = now_playing_le32(page + row + 72u);
                    matches = 1;
                }
                if (matches > 1)
                    break;
            }
        }
        if (matches > 1 || page_index == last_page || next_page == page_index)
            break;
        page_index = next_page;
    }
    munmap(memory, page_size);
    return matches == 1;
}

static enum now_playing_analysis_result now_playing_analysis_path(
    const char *track_path, char *root, size_t root_capacity, int *pdb_fd,
    char *analysis_path, size_t analysis_capacity, uint32_t *track_id)
{
    size_t track_length;
    if (!now_playing_path_length(track_path, &track_length))
        return NOW_PLAYING_ANALYSIS_INVALID_TRACK_PATH;
    if (!now_playing_find_export(track_path, track_length, root, root_capacity,
                                 pdb_fd))
        return NOW_PLAYING_ANALYSIS_EXPORT_NOT_FOUND;
    size_t root_length;
    if (!now_playing_path_length(root, &root_length))
    {
        close(*pdb_fd);
        *pdb_fd = -1;
        return NOW_PLAYING_ANALYSIS_INVALID_TRACK_PATH;
    }
    int root_is_slash = root_length == 1u && root[0] == '/';
    if (track_length <= root_length ||
        (!root_is_slash && track_path[root_length] != '/'))
    {
        close(*pdb_fd);
        *pdb_fd = -1;
        return NOW_PLAYING_ANALYSIS_INVALID_TRACK_PATH;
    }
    const char *relative = root_is_slash ? track_path : track_path + root_length;
    size_t relative_length = root_is_slash ? track_length : track_length - root_length;
    int found = now_playing_pdb_find_analysis(*pdb_fd, relative,
        relative_length, root, analysis_path, analysis_capacity, track_id);
    close(*pdb_fd);
    *pdb_fd = -1;
    return found ? NOW_PLAYING_ANALYSIS_OK : NOW_PLAYING_ANALYSIS_TRACK_NOT_FOUND;
}

static int now_playing_parse_pssi(const uint8_t *tag, size_t size,
                                  struct now_playing_phrase_map *map)
{
    static const uint8_t mask[19] = {
        0xcb, 0xe1, 0xee, 0xfa, 0xe5, 0xee, 0xad, 0xee, 0xe9, 0xd2,
        0xe9, 0xeb, 0xe1, 0xe9, 0xf3, 0xe8, 0xe9, 0xf4, 0xe1
    };
    if (!tag || size < NOW_PLAYING_ANALYSIS_TAG_HEADER_SIZE ||
        memcmp(tag, "PSSI", 4u) || now_playing_be32(tag + 4u) !=
            NOW_PLAYING_ANALYSIS_TAG_HEADER_SIZE ||
        now_playing_be32(tag + 8u) != size ||
        now_playing_be16(tag + 12u) > 1u ||
        now_playing_be16(tag + 14u) != NOW_PLAYING_ANALYSIS_ENTRY_SIZE)
        return 0;

    uint16_t count = now_playing_be16(tag + 16u);
    if (!count || count > NOW_PLAYING_ANALYSIS_MAX_PHRASES ||
        size != NOW_PLAYING_ANALYSIS_TAG_HEADER_SIZE +
                (size_t)count * NOW_PLAYING_ANALYSIS_ENTRY_SIZE)
        return 0;
    uint16_t version = now_playing_be16(tag + 12u);
    int masked = now_playing_be16(tag + 18u) > 3u;
#define PSSI_BYTE(position) ((uint8_t)(tag[(position)] ^ (masked ? \
    (uint8_t)(mask[((position) - 18u + version) % 19u] + count) : 0u)))
#define PSSI_U16(position) ((uint16_t)((uint16_t)PSSI_BYTE(position) << 8u | \
                                       PSSI_BYTE((position) + 1u)))

    uint16_t mood = PSSI_U16(18u);
    uint16_t end_beat = PSSI_U16(26u);
    if (mood < 1u || mood > 3u || !end_beat)
        return 0;

    map->mood = mood;
    map->end_beat = end_beat;
    map->count = count;
    map->bank = PSSI_BYTE(30u);
    uint8_t has_fill[NOW_PLAYING_ANALYSIS_MAX_PHRASES] = {0};
    uint16_t previous_beat = 0u;
    for (uint16_t i = 0; i < count; i++)
    {
        size_t position = NOW_PLAYING_ANALYSIS_TAG_HEADER_SIZE +
                          (size_t)i * NOW_PLAYING_ANALYSIS_ENTRY_SIZE;
        struct now_playing_phrase *phrase = &map->phrases[i];
        phrase->index = PSSI_U16(position);
        phrase->beat = PSSI_U16(position + 2u);
        phrase->kind = PSSI_U16(position + 4u);
        uint8_t k1 = PSSI_BYTE(position + 7u);
        uint8_t k2 = PSSI_BYTE(position + 9u);
        uint8_t k3 = PSSI_BYTE(position + 19u);
        /* Byte 20 is reserved. The last three bytes are the flag and BE16 beat. */
        uint8_t fill = PSSI_BYTE(position + 21u);
        has_fill[i] = fill;
        phrase->beat2 = PSSI_U16(position + 12u);
        phrase->beat3 = PSSI_U16(position + 14u);
        phrase->beat4 = PSSI_U16(position + 16u);
        phrase->fill_beat = fill ? PSSI_U16(position + 22u) : 0u;

        if (phrase->index != i + 1u || !phrase->beat ||
            phrase->beat <= previous_beat || phrase->beat >= end_beat ||
            (mood == 1u && (k1 > 1u || k2 > 1u || k3 > 1u)) || fill > 1u ||
            (fill && (phrase->fill_beat < phrase->beat ||
                      phrase->fill_beat >= end_beat)))
            return 0;
        previous_beat = phrase->beat;
        phrase->variant = 0u;
        if (mood == 1u)
        {
            if (phrase->kind == 1u || phrase->kind == 5u || phrase->kind == 6u)
                phrase->variant = k1 ? 1u : 2u;
            else if (phrase->kind == 2u)
            {
                if (!k2)
                    phrase->variant = k3 ? 2u : 1u;
                else if (!k3)
                    phrase->variant = 3u;
                else
                    return 0;
            }
            else if (phrase->kind != 3u)
                return 0;
        }
        else if (phrase->kind < 1u || phrase->kind > 10u)
        {
            return 0;
        }
    }
    for (uint16_t i = 0; i < count; i++)
    {
        const struct now_playing_phrase *phrase = &map->phrases[i];
        uint16_t phrase_end = i + 1u < count ? map->phrases[i + 1u].beat : end_beat;
        if (has_fill[i] && phrase->fill_beat >= phrase_end)
            return 0;
    }
#undef PSSI_U16
#undef PSSI_BYTE
    return 1;
}

static int now_playing_read_pssi_file(int fd, off_t file_size,
                                      struct now_playing_phrase_map *map)
{
    uint8_t header[12u];
    if (file_size < 12 || file_size > (off_t)NOW_PLAYING_ANALYSIS_MAX_FILE ||
        lseek(fd, 0, SEEK_SET) != 0 || !now_playing_read_exact(fd, header, sizeof(header)) ||
        memcmp(header, "PMAI", 4u))
        return 0;
    uint32_t header_size = now_playing_be32(header + 4u);
    uint32_t total_size = now_playing_be32(header + 8u);
    if (header_size < 12u || header_size > (uint32_t)file_size ||
        total_size != (uint32_t)file_size)
        return 0;

    off_t position = (off_t)header_size;
    int found = 0;
    while (position < file_size)
    {
        uint8_t tag_header[12u];
        if (file_size - position < (off_t)sizeof(tag_header) ||
            lseek(fd, position, SEEK_SET) != position ||
            !now_playing_read_exact(fd, tag_header, sizeof(tag_header)))
            return 0;
        uint32_t tag_header_size = now_playing_be32(tag_header + 4u);
        uint32_t tag_size = now_playing_be32(tag_header + 8u);
        if (tag_header_size < 12u || tag_header_size > tag_size ||
            tag_size > (uint32_t)(file_size - position))
            return 0;
        if (!memcmp(tag_header, "PSSI", 4u))
        {
            if (found || tag_size > NOW_PLAYING_ANALYSIS_TAG_HEADER_SIZE +
                                     NOW_PLAYING_ANALYSIS_MAX_PHRASES *
                                     NOW_PLAYING_ANALYSIS_ENTRY_SIZE)
                return 0;
            uint8_t tag[NOW_PLAYING_ANALYSIS_TAG_HEADER_SIZE +
                        NOW_PLAYING_ANALYSIS_MAX_PHRASES *
                        NOW_PLAYING_ANALYSIS_ENTRY_SIZE];
            if (lseek(fd, position, SEEK_SET) != position ||
                !now_playing_read_exact(fd, tag, tag_size) ||
                !now_playing_parse_pssi(tag, tag_size, map))
                return 0;
            found = 1;
        }
        position += (off_t)tag_size;
    }
    return found;
}

static int now_playing_read_beat_grid_file(int fd, off_t file_size,
                                           const struct rx3_memory_service *memory,
                                           const void *owner,
                                           struct now_playing_phrase_map *map)
{
    uint8_t header[12u];
    if (!memory || !memory->reserve || !memory->settle || !memory->abandon ||
        !memory->release || file_size < 12 ||
        file_size > (off_t)NOW_PLAYING_ANALYSIS_MAX_FILE ||
        lseek(fd, 0, SEEK_SET) != 0 ||
        !now_playing_read_exact(fd, header, sizeof(header)) ||
        memcmp(header, "PMAI", 4u))
        return 0;
    uint32_t header_size = now_playing_be32(header + 4u);
    uint32_t total_size = now_playing_be32(header + 8u);
    if (header_size < 12u || header_size > (uint32_t)file_size ||
        total_size != (uint32_t)file_size)
        return 0;

    off_t position = (off_t)header_size;
    while (position < file_size)
    {
        uint8_t tag_header[12u];
        if (file_size - position < (off_t)sizeof(tag_header) ||
            lseek(fd, position, SEEK_SET) != position ||
            !now_playing_read_exact(fd, tag_header, sizeof(tag_header)))
            return 0;
        uint32_t tag_header_size = now_playing_be32(tag_header + 4u);
        uint32_t tag_size = now_playing_be32(tag_header + 8u);
        if (tag_header_size < 12u || tag_header_size > tag_size ||
            tag_size > (uint32_t)(file_size - position))
            return 0;
        if (!memcmp(tag_header, "PQTZ", 4u))
        {
            uint8_t grid_header[12u];
            if (tag_header_size < 24u || tag_size < 24u ||
                lseek(fd, position + 12, SEEK_SET) != position + 12 ||
                !now_playing_read_exact(fd, grid_header, sizeof(grid_header)))
                return 0;
            uint32_t count = now_playing_be32(grid_header + 8u);
            if (!count || count > NOW_PLAYING_ANALYSIS_MAX_BEATS ||
                tag_size != 24u + count * 8u)
                return 0;
            unsigned long bytes = (unsigned long)count * sizeof(uint32_t);
            bytes = (bytes + 4095u) & ~4095u;
            if (!memory->reserve(owner, bytes, 8192u))
                return 0;
            void *allocation = mmap(0, bytes, PROT_READ | PROT_WRITE,
                                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (allocation == MAP_FAILED)
            {
                memory->abandon(owner, bytes);
                return 0;
            }
            memory->settle(owner, bytes);
            uint32_t *times = allocation;
            uint8_t entries[4096u];
            uint32_t loaded = 0;
            uint32_t previous_time = 0;
            off_t entry_position = position + 24;
            int valid = 1;
            while (loaded < count && valid)
            {
                uint32_t chunk = count - loaded;
                if (chunk > sizeof(entries) / 8u)
                    chunk = sizeof(entries) / 8u;
                size_t chunk_bytes = (size_t)chunk * 8u;
                if (lseek(fd, entry_position, SEEK_SET) != entry_position ||
                    !now_playing_read_exact(fd, entries, chunk_bytes))
                    break;
                for (uint32_t i = 0; i < chunk; i++)
                {
                    const uint8_t *entry = entries + i * 8u;
                    uint16_t bar_beat = now_playing_be16(entry);
                    uint16_t tempo = now_playing_be16(entry + 2u);
                    uint32_t time_ms = now_playing_be32(entry + 4u);
                    if (bar_beat < 1u || bar_beat > 4u || !tempo ||
                        (loaded && time_ms <= previous_time)) {
                        valid = 0;
                        break;
                    }
                    times[loaded++] = time_ms;
                    previous_time = time_ms;
                }
                entry_position += (off_t)chunk_bytes;
            }
            if (loaded != count)
            {
                (void)munmap(allocation, bytes);
                memory->release(owner, bytes);
                return 0;
            }
            map->beat_times_ms = times;
            map->beat_count = count;
            map->beat_grid_bytes = bytes;
            return 1;
        }
        position += (off_t)tag_size;
    }
    return 0;
}

static enum now_playing_analysis_result now_playing_load_phrase_map(
    const char *track_path, const struct rx3_memory_service *memory,
    const void *owner, struct now_playing_phrase_map *map)
{
    char root[NOW_PLAYING_ANALYSIS_PATH_MAX];
    char analysis_path[NOW_PLAYING_ANALYSIS_PATH_MAX];
    int pdb_fd = -1;
    uint32_t track_id = 0u;
    enum now_playing_analysis_result result = now_playing_analysis_path(
        track_path, root, sizeof(root), &pdb_fd, analysis_path,
        sizeof(analysis_path), &track_id);
    if (result != NOW_PLAYING_ANALYSIS_OK)
        return result;

    size_t length = 0;
    if (!now_playing_path_length(analysis_path, &length) || length < 5u)
        return NOW_PLAYING_ANALYSIS_UNSUPPORTED_PATH;
    const char *suffix = analysis_path + length - 4u;
    if (!(suffix[0] == '.' &&
          (suffix[1] == 'D' || suffix[1] == 'd') &&
          (suffix[2] == 'A' || suffix[2] == 'a') &&
          (suffix[3] == 'T' || suffix[3] == 't')))
        return NOW_PLAYING_ANALYSIS_UNSUPPORTED_PATH;
    char ext_path[NOW_PLAYING_ANALYSIS_PATH_MAX];
    memcpy(ext_path, analysis_path, length + 1u);
    ext_path[length - 3u] = 'E';
    ext_path[length - 2u] = 'X';
    ext_path[length - 1u] = 'T';
    int fd = open(ext_path, O_RDONLY);
    result = NOW_PLAYING_ANALYSIS_EXT_NOT_FOUND;
    if (fd >= 0)
    {
        result = now_playing_read_pssi_file(fd, lseek(fd, 0, SEEK_END), map)
            ? NOW_PLAYING_ANALYSIS_OK : NOW_PLAYING_ANALYSIS_EXT_INVALID;
        close(fd);
    }
    /* A missing or partially decoded PSSI must not suppress the DAT grid. */
    if (result != NOW_PLAYING_ANALYSIS_OK)
        memset(map, 0, sizeof(*map));
    fd = open(analysis_path, O_RDONLY);
    if (fd >= 0)
    {
        off_t file_size = lseek(fd, 0, SEEK_END);
        (void)now_playing_read_beat_grid_file(fd, file_size, memory, owner, map);
        close(fd);
    }
    map->track_id = track_id;
    return result;
}

#endif /* RX3_NOW_PLAYING_ANALYSIS_H */
