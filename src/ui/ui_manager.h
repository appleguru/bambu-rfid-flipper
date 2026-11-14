#pragma once

#include "../bambu_rfid.h"
#include "../bambu_reader.h"
#include "../magic/magic_writer.h"

#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <notification/notification.h>

class BrUiManager {
public:
    explicit BrUiManager(BrApp& app);
    ~BrUiManager();

    bool init();
    void run();

private:
    enum class Screen : uint8_t {
        MainMenu,
        Advanced,
        Scan,
        Browse,
        Detail,
        Write,
        Wipe,
        About,
        UnlockedCuidWarning,
    };
    enum CustomEvent : uint32_t {
        ScanProgress = 1,
        ScanDone = 2,
        WriteProgress = 3,
        WriteDone = 4,
        WipeProgress = 5,
        WipeDone = 6,
        DictionaryDone = 7,
    };

    enum class WriteSide : uint8_t { Left, Right };

    static constexpr uint8_t StackMax = 8;
    static constexpr uint8_t VisibleRows = 4;
    static constexpr uint8_t BrowseDepthMax = 8;

    BrApp& app_;
    ViewDispatcher* dispatcher_;
    View* view_;
    NotificationApp* notification_;
    Screen stack_[StackMax];
    uint8_t depth_;

    uint8_t menu_index_;
    uint8_t advanced_index_;
    // Advanced > Unlocked CUID test mode. Held in memory only, so every launch
    // starts with it off.
    bool allow_unlocked_cuid_;
    uint16_t cuid_warning_offset_;
    mutable uint16_t cuid_warning_scroll_max_;
    uint16_t browse_index_;
    // Folder shown in Browse, relative to BR_TAGS_DIR ("" is the root). saved_
    // always lists this folder.
    char browse_dir_[BR_PATH_MAX];
    uint8_t browse_depth_;
    uint16_t browse_parent_index_[BrowseDepthMax];
    uint16_t detail_offset_;
    uint16_t about_offset_;
    uint16_t write_offset_;
    mutable uint16_t write_scroll_max_;
    uint16_t wipe_offset_;
    mutable uint16_t wipe_scroll_max_;
    BrSavedEntry saved_[BR_MAX_SAVED];
    uint16_t saved_count_;
    BrTagInfo current_info_;
    char current_source_[BR_PATH_MAX];
    bool current_from_browse_;

    FuriThread* scan_thread_;
    volatile bool scan_cancel_;
    BrScanContext scan_context_;
    BrScanResult scan_result_;
    bool scan_running_;

    FuriThread* write_thread_;
    volatile bool write_cancel_;
    BrWriteContext write_context_;
    BrWriteResult write_result_;
    bool write_running_;
    bool write_confirmed_;
    WriteSide write_side_;
    char write_source_[BR_PATH_MAX];
    char write_uid_hex_[BR_UID_SIZE * 2U + 1U];
    // Set after a verified left write: Hold OK then writes right_source_.
    bool right_ready_;
    bool right_is_copy_;
    // The left tag of the current pair is an unlocked test-mode CUID clone.
    bool left_unlocked_;
    char right_source_[BR_PATH_MAX];
    char right_uid_hex_[BR_UID_SIZE * 2U + 1U];

    FuriThread* wipe_thread_;
    volatile bool wipe_cancel_;
    BrWipeContext wipe_context_;
    BrWriteResult wipe_result_;
    bool wipe_running_;
    bool wipe_confirmed_;

    FuriThread* dictionary_thread_;
    uint8_t dictionary_pending_uids_[BR_MAX_SAVED][BR_UID_SIZE];
    size_t dictionary_pending_count_;
    uint8_t dictionary_seen_uids_[BR_MAX_SAVED][BR_UID_SIZE];
    size_t dictionary_seen_count_;
    size_t dictionary_seen_next_;

    bool push(Screen screen);
    bool pop();
    Screen screen() const;
    void enterScreen(Screen screen);
    void refresh();

    void startScan();
    void stopScan();
    void finishScan();
    void startWrite();
    void startRightWrite();
    void prepareRightWrite();
    void stopWrite();
    void finishWrite();
    void startWipe();
    void stopWipe();
    void finishWipe();
    void reloadSaved();
    bool openSaved(uint16_t index);
    bool openBrowseFolder(uint16_t index);
    bool leaveBrowseFolder();
    void queueDictionaryUid(const uint8_t uid[BR_UID_SIZE]);
    void queueSavedUidsForDictionary();
    void startPendingDictionarySync();
    void finishDictionarySync();
    void stopDictionarySync();
    static int32_t dictionaryWorker(void* context);
    void updateTagLed();
    void setTagLed(const BrTagInfo& info);
    void resetTagLed();

    void draw(Canvas* canvas);
    bool input(InputEvent* event);
    bool custom(uint32_t event);
    bool back();

    void drawHeader(Canvas* canvas, const char* title) const;
    void drawMainMenu(Canvas* canvas) const;
    void drawAdvanced(Canvas* canvas) const;
    void drawScan(Canvas* canvas) const;
    void drawBrowse(Canvas* canvas) const;
    void drawDetail(Canvas* canvas) const;
    void drawWrite(Canvas* canvas) const;
    void drawWipe(Canvas* canvas) const;
    void drawAbout(Canvas* canvas) const;
    void drawUnlockedCuidWarning(Canvas* canvas) const;

    uint16_t detailCount() const;
    void detailLine(uint16_t index, char* out, size_t out_size) const;

    static void drawCallback(Canvas* canvas, void* model);
    static bool inputCallback(InputEvent* event, void* context);
    static bool customCallback(void* context, uint32_t event);
    static bool navigationCallback(void* context);
};
