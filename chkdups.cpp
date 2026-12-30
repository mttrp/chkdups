//
// Created by metatropeas on 10/7/26.
//

#include <atomic>
#include <iostream>
#include <string>
#include <filesystem>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "xxhash.h"
#include "ff.h"

namespace fs = std::filesystem;
using namespace std::chrono_literals;

std::string path_to_dir;
bool remove_dups_mode = false;

void error(const std::string& message) {
    std::cerr << "Error: " << message << std::endl;
    std::exit(1);
}

void print_help() {
    std::cout << "Usage: chkdups [options] path_to_dir\n\n";
    std::cout << "Options:\n";
    std::cout << "\t-h, --help: Print info about the program and exit\n";
    std::cout << "\t-r, --remove: Automatically remove all duplicates\n";
}

XXH64_hash_t get_hash64(const fs::directory_entry& entry) {
    std::string fileData;

    ff::readFullFile(entry.path(), fileData);

    return XXH3_64bits(fileData.data(), fileData.size());
}

std::map<XXH64_hash_t, std::vector<fs::directory_entry>> entries;
std::mutex hashing_mutex;
std::atomic<bool> hashing_done = false;
std::atomic<size_t> hashing_files = 0;

void push_entry(const fs::directory_entry& entry, XXH64_hash_t hash) {
    std::lock_guard guard(hashing_mutex);

    auto& ls = entries[hash];

    ls.emplace_back(entry);
}

size_t get_entries_num() {
    std::lock_guard guard(hashing_mutex);

    return entries.size();
}

void para_hash_entries(fs::path path) {
    std::vector<fs::directory_entry> files;
    for (const fs::directory_entry& entry : fs::directory_iterator(path)) {
        if (!entry.is_regular_file())
            continue;

        files.emplace_back(entry);
    }
    hashing_files = files.size();

    for (const auto& ent : files) {
        push_entry(ent, get_hash64(ent));
    }

    hashing_done = true;
}

void chkdups(const fs::path& path) {
    std::thread paraThread(para_hash_entries, path);
    paraThread.detach();

    while (!hashing_done) {
        std::this_thread::sleep_for(0.1s);

        std::cout << "Hashing directory entries... ";

        if (hashing_files) {
            std::cout << get_entries_num();
            std::cout << " / ";
            std::cout << hashing_files;
            std::cout << " files";
        }

        std::cout << "\r";
        std::cout.flush();
    }

    std::cout << "\nDone\n";
    std::cout << "Searching for collisions...\n";

    int dupsCount = 0;

    for (const auto& [h, ls] : entries) {
        if (ls.size() < 2)
            continue;

        std::cout << "Entry: " << ls[0].path().filename() << "\n";
        std::cout << "\t has " << ls.size() - 1 << " dup(s)\n";

        dupsCount += ls.size() - 1;

        if (remove_dups_mode) {
            for (int i = 1; i < ls.size(); i++) {
                fs::remove(ls[i].path());
            }
        }
    }

    if (!dupsCount) {
        std::cout << "No dups were found\n";
        return;
    }

    std::cout << dupsCount << " dups were found\n";

    if (remove_dups_mode)
        std::cout << "Removed all successfully\n";
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];

        if (arg[0] != '-') {
            if (!path_to_dir.empty())
                error("Too many input paths");

            path_to_dir = arg;
            continue;
        }

        if (arg == "-h" || arg == "--help") {
            print_help();
            return 0;
        }
        if (arg == "-r" || arg == "--remove") {
            remove_dups_mode = true;
            continue;
        }
        error("Invalid option: " + arg);
    }

    if (path_to_dir.empty())
        error("No input directory");

    chkdups(path_to_dir);

    return 0;
}
