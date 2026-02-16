#ifndef COMMIT_HPP
#define COMMIT_HPP

#include "diff2.hpp"
#include "utils copy.hpp"
#include <ctime>
#include <filesystem>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

const fs::path current_path = fs::current_path();
const fs::path shit_dir = current_path / ".shit";
const fs::path objects_dir = shit_dir / "objects";
const fs::path versions_dir = shit_dir / "versions";
const fs::path commits_dir = shit_dir / "commits";
const fs::path diffs_dir = shit_dir / "diffs";
const fs::path head_file = shit_dir / "HEAD.txt";
const fs::path index_file = shit_dir / "index.txt";
const fs::path stage_file = shit_dir / "stage.txt";

struct CommitFile {
    std::string path;
    std::string hash;

    static bool _elem_writer(const CommitFile &cf, std::ofstream &file) {
        return write_string_to_file(cf.path, file) &&
               write_string_to_file(cf.hash, file) && !file.fail();
    }
    static bool _elem_reader(CommitFile &cf, std::ifstream &file) {
        return read_string_from_file(cf.path, file) &&
               read_string_from_file(cf.hash, file) && !file.fail();
    }
};

struct CommitFileChange {
    std::string path;
    std::string hash_before;
    std::string hash_after;
    std::vector<DiffOp> diff_ops;

    CommitFileChange() = default;
    CommitFileChange(std::string p, std::string h_b, std::string h_a,
                     std::vector<DiffOp> diffs)
        : path(std::move(p)), hash_before(std::move(h_b)), hash_after(std::move(h_a)),
          diff_ops(std::move(diffs)) {}

    static bool _elem_writer(const CommitFileChange &cfc, std::ofstream &file) {
        return (write_string_to_file(cfc.path, file) &&
                write_string_to_file(cfc.hash_before, file) &&
                write_string_to_file(cfc.hash_after, file) &&

                write_vector_to_file(cfc.diff_ops, file, DiffOp::_elem_writer));
    }

    static bool _elem_reader(CommitFileChange &cfc, std::ifstream &file) {
        return (read_string_from_file(cfc.path, file) &&
                read_string_from_file(cfc.hash_before, file) &&
                read_string_from_file(cfc.hash_after, file) &&

                read_vector_from_file(cfc.diff_ops, file, DiffOp::_elem_reader));
    }
};

struct Commit {
    std::string id;        // Хэш содержимого коммита (пока хэш только автора и сообщения)
    std::string parent_id; // id предыдущего коммита (пустой для первого)
    std::string author;    // Автор
    std::string message;   // Сообщение
    std::time_t timestamp; // UNIX-время создания

    std::vector<CommitFile> tracked_files; // Все отслеживаемые файлы

    std::vector<std::string> added_files;   // Файлы, добавленные в текущем коммите
    std::vector<std::string> deleted_files; // Файлы, удалённые в текущем коммите
    std::vector<CommitFileChange>
        modified_files; // Файлы, модифицированные в текущем коммите

    bool write_to_file(fs::path path) {
        std::ofstream file(path, std::ios::binary);
        if (!file || !file.is_open()) {
            std::cerr << "Error: cannot open file " << path << std::endl;
            return false;
        }

        if (!write_string_to_file(parent_id, file)) {
            std::cerr << "Error: cannot write string " << parent_id << " to file "
                      << std::endl;
            return false;
        }
        if (!write_string_to_file(author, file)) {
            std::cerr << "Error: cannot write string " << author << " to file "
                      << std::endl;
            return false;
        }
        if (!write_string_to_file(message, file)) {
            std::cerr << "Error: cannot write string " << message << " to file "
                      << std::endl;
            return false;
        }

        if (!file.write(reinterpret_cast<const char *>(&timestamp), sizeof(time_t))) {
            std::cerr << "Error: cannot write time_t " << timestamp << " to file "
                      << std::endl;
            return false;
        }

        try {
            if (!write_vector_to_file(tracked_files, file, CommitFile::_elem_writer)) {
                return false;
            }
        } catch (...) {
            std::cerr << "Error: cannot write vector tracked_files" << std::endl;
            return false;
        }

        try {
            if (!write_vector_to_file(added_files, file, write_string_to_file)) {
                return false;
            }
        } catch (...) {
            std::cerr << "Error: cannot write vector added_files" << std::endl;
            return false;
        }
        try {
            if (!write_vector_to_file(deleted_files, file, write_string_to_file)) {
                return false;
            }
        } catch (...) {
            std::cerr << "Error: cannot write vector deleted_files" << std::endl;
            return false;
        }

        try {
            if (!write_vector_to_file(modified_files, file,
                                      CommitFileChange::_elem_writer)) {
                return false;
            }
        } catch (...) {
            std::cerr << "Error: cannot write vector modified_files" << std::endl;
            return false;
        }

        return true;
    }

    bool load_from_file(fs::path path) {
        std::ifstream file(path, std::ios::binary);
        if (!file || !file.is_open()) {
            std::cerr << "Error: cannot open file " << path << std::endl;
            return false;
        }

        id = path.filename().string();

        if (!read_string_from_file(parent_id, file)) {
            std::cerr << "Error: cannot read parent_id from file " << path << std::endl;
            return false;
        }
        if (!read_string_from_file(author, file)) {
            std::cerr << "Error: cannot read author from file " << path << std::endl;
            return false;
        }
        if (!read_string_from_file(message, file)) {
            std::cerr << "Error: cannot read message from file " << path << std::endl;
            return false;
        }

        if (!file.read(reinterpret_cast<char *>(&timestamp), sizeof(time_t))) {
            std::cerr << "Error: cannot read timestamp from file " << path << std::endl;
            return false;
        }

        try {
            if (!read_vector_from_file(tracked_files, file, CommitFile::_elem_reader)) {
                std::cerr << "Error: cannot read vector tracked_files from file " << path
                          << std::endl;
                return false;
            }
        } catch (...) {
            std::cerr << "Exception: cannot read vector tracked_files from file " << path
                      << std::endl;
            return false;
        }

        try {
            if (!read_vector_from_file(added_files, file, read_string_from_file)) {
                std::cerr << "Error: cannot read vector added_files from file " << path
                          << std::endl;
                return false;
            }
        } catch (...) {
            std::cerr << "Exception: cannot read vector added_files from file " << path
                      << std::endl;
            return false;
        }

        try {
            if (!read_vector_from_file(deleted_files, file, read_string_from_file)) {
                std::cerr << "Error: cannot read vector deleted_files from file " << path
                          << std::endl;
                return false;
            }
        } catch (...) {
            std::cerr << "Exception: cannot read vector deleted_files from file " << path
                      << std::endl;
            return false;
        }

        try {
            if (!read_vector_from_file(modified_files, file,
                                       CommitFileChange::_elem_reader)) {
                std::cerr << "Error: cannot read vector modified_files from file " << path
                          << std::endl;
                return false;
            }
        } catch (...) {
            std::cerr << "Exception: cannot read vector modified_files from file " << path
                      << std::endl;
            return false;
        }

        return true;
    }

    void print() const {
        std::cout << "commit " << id << '\n'
                  << '\t' << "parent: " << parent_id << '\n'
                  << '\t' << "author: " << author << '\n'
                  << '\t' << "message: " << message << '\n'
                  << '\t' << "time: " << timestamp << '\n';
        std::cout << "\tadded files: " << added_files.size() << '\n';
        for (const auto &file : added_files) {
            std::cout << "\t  " << file << '\n';
        }
        std::cout << "\tdeleted files: " << deleted_files.size() << '\n';
        for (const auto &file : deleted_files) {
            std::cout << "\t  " << file << '\n';
        }
        std::cout << "\tmodified files: " << modified_files.size() << '\n';
        for (const auto &fileinfo : modified_files) {
            std::cout << "\t  " << fileinfo.path << '\n'
                      << "\t\thash before: " << fileinfo.hash_before << '\n'
                      << "\t\thash after: " << fileinfo.hash_after << '\n';
        }
        std::cout << std::endl;
    }

    void
    get_tracked_files_hash_lookup(std::unordered_map<std::string, std::string> &dest) {
        dest.reserve(tracked_files.size());
        for (const auto &file : tracked_files) {
            dest.emplace(file.path, file.hash);
        }
        return;
    }
};

std::string get_current_commit_id() {
    std::fstream head(head_file);
    if (!head) {
        std::cerr << "No HEAD found at " << head_file << std::endl;
        // return "";
    }
    std::string line;
    std::getline(head, line);
    return line;
}

std::unordered_set<std::string> get_tracked_files() {
    std::ifstream idx(index_file);
    if (!idx) {
        std::cerr << "No index.txt found at " << index_file << std::endl;
        return {};
    }
    std::unordered_set<std::string> result;
    std::string line;
    while (std::getline(idx, line)) {
        if (line.empty())
            continue;
        fs::path file_path = current_path / line;
        if (!fs::exists(file_path)) {
            std::cerr << "Tracked file " << file_path << " not found" << std::endl;
            continue;
        }
        result.insert(line);
    }
    return result;
}

std::unordered_set<std::string> get_staged_files() {
    std::ifstream stage(stage_file);
    if (!stage) {
        std::cerr << "No stage.txt found at " << stage_file << std::endl;
        return {};
    }
    std::unordered_set<std::string> result;
    std::string line;
    while (std::getline(stage, line)) {
        if (line.empty())
            continue;
        fs::path file_path = current_path / line;
        if (!fs::exists(file_path)) {
            std::cerr << "Staged file " << file_path << " not found" << std::endl;
            continue;
        }
        result.insert(line);
    }
    return result;
}

std::unordered_set<std::string> collect_all_files(const fs::path &root) {

    std::error_code err;
    std::unordered_set<std::string> res;

    for (const auto &entry : fs::recursive_directory_iterator(
             root, fs::directory_options::skip_permission_denied, err)) {
        if (err) {
            std::cerr << err.message() << std::endl;
            err.clear();
            continue;
        }
        if (!fs::is_regular_file(entry)) {
            continue;
        }
        fs::path rel_path;

        rel_path = fs::relative(entry.path(), root, err);

        if (err) {
            std::cerr << err.message() << std::endl;
            err.clear();
            continue;
        }

        if (!rel_path.empty()) {
            if (rel_path.begin()->string() == ".shit") {
                continue;
            }
            res.emplace(rel_path.string());
        }
    }
    return res;
}

std::pair<bool, std::vector<DiffOp>>
create_diff_file(const fs::path &compressed_file_path, const fs::path &modified_file_path,
                 const fs::path &diff_file_dest) {
    std::vector<DiffOp> diff_ops;

    std::vector<char> old_data, new_data;

    decompress_file(compressed_file_path, objects_dir / "tmp.bin");

    try {
        std::ifstream f_old(objects_dir / "tmp.bin", std::ios::binary);
        std::ifstream f_new(modified_file_path, std::ios::binary);

        if (f_old && f_new) {
            old_data.assign(std::istreambuf_iterator<char>(f_old), {});
            new_data.assign(std::istreambuf_iterator<char>(f_new), {});
        }
    } catch (...) {
        std::cerr << "Error: failed to read file contents for diff: "
                  << modified_file_path << std::endl;
    }

    diff_ops = myers_diff(old_data, new_data);

    write_diff(diff_file_dest.string() + ".diff", diff_ops);

    return {true, diff_ops};
}

void update_working_directory_state(
    std::unordered_set<std::string> &tracked, std::unordered_set<std::string> &staged,
    const std::unordered_set<std::string> &all_files,
    const std::unordered_map<std::string, std::string> &prev_commit_lookup) {

    for (const auto &file : all_files) {
        if (tracked.find(file) == tracked.end()) {
            tracked.emplace(file);
            staged.emplace(file);
        }
    }

    std::vector<std::string> to_delete;
    for (const auto &file : tracked) {
        if (all_files.find(file) == all_files.end())
            to_delete.push_back(file);
    }
    for (const auto &file : to_delete) {
        tracked.erase(file);
        staged.emplace(file);
    }
    to_delete.clear();

    for (const auto &file : staged) {
        if (tracked.find(file) == tracked.end() &&
            prev_commit_lookup.find(file) == prev_commit_lookup.end()) {
            to_delete.push_back(file);
        }
    }
    for (const auto &file : to_delete) {
        staged.erase(file);
    }

    for (const auto &file : tracked) {
        if (prev_commit_lookup.find(file) != prev_commit_lookup.end() &&
            prev_commit_lookup.at(file) != xxhash_file(current_path / file)) {
            staged.emplace(file);
        }
    }
}

void update_commit_diff_state(
    Commit &commit, const std::unordered_set<std::string> &tracked,
    const std::unordered_set<std::string> &staged,
    const std::unordered_map<std::string, std::string> &prev_commit_lookup,
    const fs::path &root, const fs::path &_objects_dir, const fs::path &_diffs_dir) {
    for (const auto &file : staged) {

        if (prev_commit_lookup.find(file) != prev_commit_lookup.end()) {
            if (tracked.find(file) == tracked.end()) {
                commit.deleted_files.push_back(file);
            } else {
                if (std::string hash = xxhash_file(root / file);
                    hash != prev_commit_lookup.at(file)) {

                    auto [success, diff_ops] =
                        create_diff_file(_objects_dir / prev_commit_lookup.at(file),
                                         root / file, _diffs_dir / hash);
                    if (!success) {
                        // TODO: сообщение об ошибке
                    } else {
                        commit.modified_files.emplace_back(
                            file, prev_commit_lookup.at(file), hash, diff_ops);
                    }
                }
            }
        } else {
            commit.added_files.push_back(file);
        }
    }
}

void update_commit_tracked_files_and_compress(
    Commit &commit, const std::unordered_set<std::string> &tracked,
    const std::unordered_set<std::string> &staged,
    const std::unordered_map<std::string, std::string> &prev_commit_lookup,
    const fs::path &root, const fs::path &_objects_dir) {

    for (const auto &file : tracked) {
        CommitFile cf;
        cf.path = file;

        if (staged.find(file) != staged.end()) {
            cf.hash = xxhash_file(root / file);

            auto obj_path = _objects_dir / cf.hash;
            if (!fs::exists(obj_path)) {
                compress_file(root / file, obj_path);
            }
        } else {
            if (prev_commit_lookup.find(file) != prev_commit_lookup.end()) {
                cf.hash = prev_commit_lookup.at(file);
            } else {
                cf.hash = xxhash_file(current_path / file);
                fs::path obj_path = _objects_dir / cf.hash;
                if (!fs::exists(obj_path))
                    compress_file(root / file, obj_path);
            }
        }

        commit.tracked_files.push_back(cf);
    }
}

std::pair<bool, Commit> gen_commit(const std::string &author,
                                          const std::string &msg) {
    std::string prev_commit_id = get_current_commit_id();
    Commit prev_commit;
    if (!prev_commit_id.empty()) {
        if (!prev_commit.load_from_file(commits_dir / (prev_commit_id + ".bin"))) {
            std::cerr << "Error: unable to load commit "
                      << commits_dir / (prev_commit_id + ".bin") << std::endl;
            return {false, prev_commit};
        }
    }

    std::unordered_map<std::string, std::string> prev_hash;
    prev_commit.get_tracked_files_hash_lookup(prev_hash);

    Commit commit;
    commit.author = author;
    commit.message = msg;
    commit.timestamp = std::time(nullptr);

    if(!prev_commit_id.empty()){
        commit.parent_id = prev_commit_id;
    }

    std::unordered_set<std::string> all_files = collect_all_files(current_path);
    std::unordered_set<std::string> staged = get_staged_files();
    std::unordered_set<std::string> tracked = get_tracked_files();

    update_working_directory_state(tracked, staged, all_files, prev_hash);

    update_commit_diff_state(commit, tracked, staged, prev_hash, current_path,
                             objects_dir, diffs_dir);

    update_commit_tracked_files_and_compress(commit, tracked, staged, prev_hash,
                                             current_path, objects_dir);

    std::string content =
        commit.author + commit.message + std::to_string(commit.timestamp);

    commit.id = xxhash_bytes(content.c_str(), content.size());

    std::ofstream(stage_file, std::ios::trunc).close();
    std::ofstream(head_file, std::ios::trunc) << commit.id;
    std::ofstream idx(index_file, std::ios::trunc);
    for (const auto &filename : tracked) {
        idx << filename << std::endl;
    }

    if (commit.write_to_file(commits_dir / (commit.id + ".bin"))) {
        return {true, commit};
    }
    return {false, prev_commit};
}

bool compare_commits(const Commit &a, const Commit &b) {
    return a.timestamp < b.timestamp;
}

std::set<Commit, bool (*)(const Commit &, const Commit &)> commit_history() {
    std::set<Commit, bool (*)(const Commit &, const Commit &)> history(compare_commits);
    Commit c;
    for (auto &entry : fs::directory_iterator(commits_dir)) {
        if (c.load_from_file(entry.path())) {
            history.emplace(c);
        } else {
            std::cerr << "Error: unable to load commit from file " << entry.path()
                      << std::endl;
        }
    }
    return history;
}

#endif // COMMIT_HPP