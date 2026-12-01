// The card's files, for the game code (platform/platform.h). Paths are the
// board's: "/GOLDBOX/<game folder>/<file>" (games::kRootDir) - a platform
// maps them onto its own storage. A File is a handle shared by its copies
// (the last copy gone closes it; close() closes it for all), as Arduino's.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

#include "engine/dax.h"

namespace plat {

// What a platform's file is (its own class behind this)
class FileImpl {
public:
    virtual ~FileImpl() = default;
    virtual bool        ok() const = 0;
    virtual size_t      size() = 0;
    virtual bool        seek(uint32_t pos) = 0;
    virtual int         read(uint8_t* buf, size_t n) = 0;
    virtual size_t      write(const uint8_t* buf, size_t n) = 0;
    virtual void        close() = 0;
    // Closed, and its last buffered bytes written? (a platform that can't tell:
    // true once closed - code review m6; not pure, so a platform need not have it)
    virtual bool        close_ok() { close(); return true; }
    virtual bool        is_dir() const = 0;
    virtual const char* name() const = 0;                       // a folder's entry: its own name
    virtual std::shared_ptr<FileImpl> next() = 0;               // a folder: its next entry (nullptr: no more)
};

class File {
public:
    File() = default;
    explicit File(std::shared_ptr<FileImpl> p) : p_(std::move(p)) {}
    explicit operator bool() const { return p_ && p_->ok(); }
    size_t size() const { return p_ ? p_->size() : 0; }
    bool seek(uint32_t pos) { return p_ && p_->seek(pos); }
    int read(uint8_t* buf, size_t n) { return p_ ? p_->read(buf, n) : 0; }
    size_t write(const uint8_t* buf, size_t n) { return p_ ? p_->write(buf, n) : 0; }
    void close()
    {
        if (p_) p_->close();
        p_.reset();
    }
    // close() that says whether the file's last bytes reached the card (for a
    // file just written: a save's, a setting's)
    bool close_checked()
    {
        const bool ok = !p_ || p_->close_ok();
        p_.reset();
        return ok;
    }
    bool isDirectory() const { return p_ && p_->is_dir(); }
    const char* name() const { return p_ ? p_->name() : ""; }
    // A folder's next entry (an invalid File: no more)
    File openNextFile() { return p_ ? File(p_->next()) : File(); }

private:
    std::shared_ptr<FileImpl> p_;
};

// The card ready (mounted; tried again later when it wasn't). False: no card.
bool card_ready();
// mode "r" (a folder too), "w" (made / emptied), "a" (added to)
File open(const char* path, const char* mode = "r");
bool exists(const char* path);
bool remove(const char* path);
bool mkdir(const char* path);
// Removes an empty folder (false: not there, not empty, or refused)
bool rmdir(const char* path);
// A symbolic link (the Linux / Android front ends; the code review M5, 2026-12-01): Clean Up Game Files never goes
// into one - its files are somewhere else. A weak stand-in in game/tidy.cpp says no (FAT cards have none)
bool is_link(const char* path);
// Gives file `from` the name `to` (on the same card), replacing a file
// already called that. Used to write a file whole under a temporary name
// first, so a failed write never leaves `to` half written. False: `from`
// is still there (and `to` as it was, unless its removal went through).
bool rename(const char* from, const char* to);
// When the file was last written, as the player reads a date ("Nov 17 2026
// 9:41 PM", local time) - for a platform with a clock it can trust (the
// handhelds; the boards have none). A platform without it needn't define
// it: play.cpp has a weak stand-in (false: not known).
bool file_time(const char* path, char* out, size_t cap);
// When the file was last written as a number that grows with the time
// (seconds since 1970 on a platform with a clock), for telling the newest
// of several files apart - 0: not known. Optional as file_time (a weak
// stand-in in play.cpp: 0).
uint32_t file_stamp(const char* path);

// Called after each card read of a FileSource while set (nullptr: none) -
// the game's music keeps its ring filled through long loads with it
// (play.cpp music_busy; 2026-11-18, Tom: the music dropped out at every
// screen change). The hook must not use a FileSource itself.
inline void (*busy_hook)() = nullptr;

// Developer Mode's fence (Tom, 2026-11-30: Developer Mode can't corrupt a game - the PortMaster port and the Android
// app; the boards never set it): while it holds a card folder (the open game's save folder - play::dev_begin), a
// platform refuses to write, remove or rename anything in it or to make a folder there. "": none
inline char write_fence[200] = "";
inline bool fenced(const char* path)
{
    size_t n = 0;
    while (write_fence[n]) ++n;
    if (!n || !path) return false;
    for (size_t i = 0; i < n; ++i) {
        char a = path[i], b = write_fence[i];
        if (a >= 'a' && a <= 'z') a = static_cast<char>(a - 32);
        if (b >= 'a' && b <= 'z') b = static_cast<char>(b - 32);
        if (a != b) return false;
    }
    return path[n] == 0 || path[n] == '/';
}

// A DAX source over an open file, with a 512-byte read-ahead buffer
class FileSource : public dax::ByteSource {
public:
    explicit FileSource(File f) : f_(f), size_(static_cast<uint32_t>(f.size())) {}
    size_t read_at(uint32_t pos, uint8_t* buf, size_t n) override
    {
        size_t done = 0;
        while (done < n) {
            const uint32_t p = pos + static_cast<uint32_t>(done);
            if (p >= size_) break;
            if (p < cache_pos_ || p >= cache_pos_ + cache_len_) {
                if (!f_.seek(p)) break;
                const int got = f_.read(cache_, sizeof cache_);
                if (got <= 0) break;
                cache_pos_ = p;
                cache_len_ = static_cast<uint32_t>(got);
                if (busy_hook) busy_hook();
            }
            const uint32_t off = p - cache_pos_;
            uint32_t take = cache_len_ - off;
            if (take > n - done) take = static_cast<uint32_t>(n - done);
            memcpy(buf + done, cache_ + off, take);
            done += take;
        }
        return done;
    }
    uint32_t size() const override { return size_; }

private:
    File     f_;
    uint32_t size_;
    uint8_t  cache_[512];
    uint32_t cache_pos_ = 0;
    uint32_t cache_len_ = 0;
};

} // namespace plat
