#include "bambu_storage.h"
#include "bambu_tag.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace {
bool supported_extension(const char* name) {
    const char* dot = strrchr(name, '.');
    if(!dot) return false;
    return strcasecmp(dot, ".nfc") == 0 || strcasecmp(dot, ".bin") == 0;
}

bool safe_name(const char* name) {
    return name && name[0] && !strchr(name, '/') && !strchr(name, '\\') && strcmp(name, ".") != 0 &&
           strcmp(name, "..") != 0;
}

// Accepts "a/b/c" style paths below BR_TAGS_DIR. Names may contain dots, but
// no component may be empty, "." or "..".
bool safe_relative_path(const char* path) {
    if(!path || !path[0] || path[0] == '/' || strchr(path, '\\')) return false;
    const char* part = path;
    while(true) {
        const char* slash = strchr(part, '/');
        const size_t len = slash ? static_cast<size_t>(slash - part) : strlen(part);
        if(len == 0U) return false;
        if(part[0] == '.' && (len == 1U || (len == 2U && part[1] == '.'))) return false;
        if(!slash) return true;
        part = slash + 1;
    }
}

// Writes "<prefix>/<name>", or just "<name>" when prefix is empty.
bool join_path(char* out, size_t out_size, const char* prefix, const char* name) {
    const int length = (prefix && prefix[0]) ? snprintf(out, out_size, "%s/%s", prefix, name) :
                                               snprintf(out, out_size, "%s", name);
    return length > 0 && static_cast<size_t>(length) < out_size;
}

void display_name_from_info(const BrTagInfo& info, char* out, size_t out_size) {
    if(info.detailed_filament_type[0]) {
        snprintf(out, out_size, "%s %s", info.detailed_filament_type, info.uid_hex);
    } else if(info.filament_type[0]) {
        snprintf(out, out_size, "%s %s", info.filament_type, info.uid_hex);
    } else {
        snprintf(out, out_size, "%s", info.uid_hex);
    }
}

int compare_entries(const BrSavedEntry& a, const BrSavedEntry& b) {
    if(a.is_folder != b.is_folder) return a.is_folder ? -1 : 1;
    return strcasecmp(a.display_name, b.display_name);
}

void sort_entries(BrSavedEntry* entries, uint16_t count) {
    for(uint16_t i = 1; i < count; ++i) {
        BrSavedEntry current = entries[i];
        uint16_t j = i;
        while(j > 0 && compare_entries(entries[j - 1], current) > 0) {
            entries[j] = entries[j - 1];
            --j;
        }
        entries[j] = current;
    }
}

bool already_listed(const BrSavedEntry* entries, uint16_t count, const char* uid) {
    for(uint16_t i = 0; i < count; ++i) {
        if(!entries[i].is_folder && strcasecmp(entries[i].info.uid_hex, uid) == 0) return true;
    }
    return false;
}

bool add_entry(
    Storage* storage,
    BrSavedEntry* entries,
    uint16_t* count,
    uint16_t max_entries,
    const char* full_path,
    const char* source_name) {
    if(*count >= max_entries) return false;

    BrTagInfo parsed;
    if(!br_load_tag_file(storage, full_path, &parsed)) return false;
    if(already_listed(entries, *count, parsed.uid_hex)) return true;

    BrSavedEntry& entry = entries[(*count)++];
    memset(&entry, 0, sizeof(entry));
    snprintf(entry.filename, sizeof(entry.filename), "%s", source_name);
    entry.info = parsed;
    display_name_from_info(parsed, entry.display_name, sizeof(entry.display_name));
    return true;
}

enum class FolderKind : uint8_t { Ignored, Tag, Category };

// A subfolder holding a supported dump is a tag entry. A subfolder without one
// that contains further subfolders is a category the user can open. Anything
// else (empty, or only unreadable dumps) stays hidden.
FolderKind load_bundle_folder(
    Storage* storage,
    BrSavedEntry* entries,
    uint16_t* count,
    uint16_t max_entries,
    const char* base_dir,
    const char* rel_dir,
    const char* folder_name) {
    if(!safe_name(folder_name)) return FolderKind::Ignored;

    char folder_path[BR_PATH_MAX];
    char rel_folder[BR_PATH_MAX];
    if(!join_path(folder_path, sizeof(folder_path), base_dir, folder_name) ||
       !join_path(rel_folder, sizeof(rel_folder), rel_dir, folder_name))
        return FolderKind::Ignored;

    char full_path[BR_PATH_MAX];
    char source_name[BR_PATH_MAX];
    static const char* const BundleSuffixes[] = {".nfc", "-dump.bin"};
    for(size_t i = 0; i < COUNT_OF(BundleSuffixes); ++i) {
        const char* suffix = BundleSuffixes[i];
        int length = snprintf(
            full_path, sizeof(full_path), "%s/hf-mf-%s%s", folder_path, folder_name, suffix);
        if(length <= 0 || static_cast<size_t>(length) >= sizeof(full_path)) continue;
        length = snprintf(
            source_name, sizeof(source_name), "%s/hf-mf-%s%s", rel_folder, folder_name, suffix);
        if(length <= 0 || static_cast<size_t>(length) >= sizeof(source_name)) continue;
        if(add_entry(storage, entries, count, max_entries, full_path, source_name)) return FolderKind::Tag;
    }

    // Also accept compatible folders whose file base does not match the directory name.
    File* dir = storage_file_alloc(storage);
    if(!dir || !storage_dir_open(dir, folder_path)) {
        if(dir) storage_file_free(dir);
        return FolderKind::Ignored;
    }

    bool found = false;
    bool has_subfolder = false;
    FileInfo info;
    char filename[BR_NAME_MAX];
    while(!found && storage_dir_read(dir, &info, filename, sizeof(filename))) {
        if(!safe_name(filename)) continue;
        if(info.flags & FSF_DIRECTORY) {
            has_subfolder = true;
            continue;
        }
        if(!supported_extension(filename)) continue;
        if(!join_path(full_path, sizeof(full_path), folder_path, filename) ||
           !join_path(source_name, sizeof(source_name), rel_folder, filename))
            continue;
        found = add_entry(storage, entries, count, max_entries, full_path, source_name);
    }

    storage_dir_close(dir);
    storage_file_free(dir);
    if(found) return FolderKind::Tag;
    if(!has_subfolder || *count >= max_entries) return FolderKind::Ignored;

    BrSavedEntry& entry = entries[(*count)++];
    memset(&entry, 0, sizeof(entry));
    entry.is_folder = true;
    snprintf(entry.filename, sizeof(entry.filename), "%s", rel_folder);
    snprintf(entry.display_name, sizeof(entry.display_name), "%s", folder_name);
    return FolderKind::Category;
}
} // namespace

void br_storage_init(Storage* storage) {
    if(!storage) return;
    storage_common_mkdir(storage, BR_DATA_DIR);
    storage_common_mkdir(storage, BR_TAGS_DIR);
}

bool br_saved_path(const char* filename, char* out, size_t out_size) {
    if(!safe_relative_path(filename) || !out || out_size == 0U) return false;
    const int length = snprintf(out, out_size, "%s/%s", BR_TAGS_DIR, filename);
    return length > 0 && static_cast<size_t>(length) < out_size;
}

uint16_t br_saved_scan(
    Storage* storage,
    const char* rel_dir,
    BrSavedEntry* entries,
    uint16_t max_entries) {
    if(!storage || !entries || max_entries == 0U) return 0;
    if(!rel_dir) rel_dir = "";

    char base_dir[BR_PATH_MAX];
    if(rel_dir[0]) {
        if(!br_saved_path(rel_dir, base_dir, sizeof(base_dir))) return 0;
    } else {
        snprintf(base_dir, sizeof(base_dir), "%s", BR_TAGS_DIR);
    }

    File* dir = storage_file_alloc(storage);
    if(!dir || !storage_dir_open(dir, base_dir)) {
        if(dir) storage_file_free(dir);
        return 0;
    }

    uint16_t count = 0;
    FileInfo info;
    char filename[BR_NAME_MAX];
    char path[BR_PATH_MAX];
    char source_name[BR_PATH_MAX];
    while(count < max_entries && storage_dir_read(dir, &info, filename, sizeof(filename))) {
        if(!safe_name(filename)) continue;

        if(info.flags & FSF_DIRECTORY) {
            load_bundle_folder(storage, entries, &count, max_entries, base_dir, rel_dir, filename);
            continue;
        }

        // Backward compatibility with the older flat .nfc/.bin save layout.
        if(!supported_extension(filename) ||
           !join_path(path, sizeof(path), base_dir, filename) ||
           !join_path(source_name, sizeof(source_name), rel_dir, filename))
            continue;
        add_entry(storage, entries, &count, max_entries, path, source_name);
    }

    storage_dir_close(dir);
    storage_file_free(dir);
    sort_entries(entries, count);
    return count;
}
