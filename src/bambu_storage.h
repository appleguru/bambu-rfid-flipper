#pragma once

#include "bambu_rfid.h"

void br_storage_init(Storage* storage);
// Lists one level of the saved-tag tree. rel_dir is relative to BR_TAGS_DIR
// ("" or nullptr for the root). Category folders sort before tag entries.
uint16_t br_saved_scan(
    Storage* storage,
    const char* rel_dir,
    BrSavedEntry* entries,
    uint16_t max_entries);
bool br_saved_path(const char* filename, char* out, size_t out_size);
