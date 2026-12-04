#pragma once
#include <filesystem>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

// Блокируем отдельный файл: при замене самого справочника его дескриптор меняется.
class FileLock {
public:
    explicit FileLock(std::filesystem::path path) {
        path += ".lock";
#ifdef _WIN32
        handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle_ == INVALID_HANDLE_VALUE)
            throw std::system_error(GetLastError(), std::system_category(), "Не удалось открыть блокировку");
        OVERLAPPED range{};
        if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &range)) {
            const auto code = GetLastError();
            CloseHandle(handle_);
            throw std::system_error(code, std::system_category(), "Не удалось заблокировать справочник");
        }
#else
        fd_ = ::open(path.c_str(), O_CREAT | O_RDWR, 0600);
        if (fd_ == -1)
            throw std::system_error(errno, std::generic_category(), "Не удалось открыть блокировку");
        while (::flock(fd_, LOCK_EX) == -1) {
            if (errno == EINTR) continue;
            const auto code = errno;
            ::close(fd_);
            throw std::system_error(code, std::generic_category(), "Не удалось заблокировать справочник");
        }
#endif
    }
    FileLock(const FileLock&) = delete;
    FileLock& operator=(const FileLock&) = delete;
    ~FileLock() {
#ifdef _WIN32
        CloseHandle(handle_);
#else
        ::close(fd_);
#endif
    }
private:
#ifdef _WIN32
    HANDLE handle_;
#else
    int fd_;
#endif
};
