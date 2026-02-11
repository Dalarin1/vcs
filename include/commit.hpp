#include "diff2.hpp"
#include "utils copy.hpp"
#include <ctime>
#include <filesystem>
#include <set>
#include <string>
#include <unordered_set>
#include <unordered_map>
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
        if (!file) {
            return false;
        }

        id = path.filename().string();

        if (!read_string_from_file(parent_id, file)) {
            return false;
        }
        if (!read_string_from_file(author, file)) {
            return false;
        }
        if (!read_string_from_file(message, file)) {
            return false;
        }

        if (!file.read(reinterpret_cast<char *>(&timestamp), sizeof(time_t))) {
            return false;
        }

        if (!read_vector_from_file(tracked_files, file, CommitFile::_elem_reader)) {
            return false;
        }

        if (!read_vector_from_file(added_files, file, read_string_from_file)) {
            return false;
        }
        if (!read_vector_from_file(deleted_files, file, read_string_from_file)) {
            return false;
        }

        if (!read_vector_from_file(modified_files, file,
                                   CommitFileChange::_elem_reader)) {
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
/* TODO */
/* Перевести на стейдж */
Commit gen_commit(const std::string &author, const std::string &msg) {
    Commit commit;
    commit.parent_id = get_current_commit_id();
    commit.author = author;
    commit.message = msg;
    commit.timestamp = std::time(nullptr);

    // Загружаем предыдущий коммит (если есть)
    Commit prev_commit;
    if (!commit.parent_id.empty()) {
        if (!prev_commit.load_from_file(commits_dir / (commit.parent_id + ".bin"))) {
            std::cerr << "Error: cannot load commit "
                      << commits_dir / (commit.parent_id + ".bin") << std::endl;
        }
    }

    // Собираем снимок текущих staged файлов
    std::unordered_set<std::string> staged = get_staged_files();
    std::unordered_set<std::string> tracked = get_tracked_files();

    for (auto &path : tracked) {
        CommitFile cf;
        cf.path = path;
        cf.hash = xxhash_file(current_path / path);

        fs::path obj_path = objects_dir / cf.hash;
        if (!fs::exists(obj_path)) {
            if (!compress_file(current_path / cf.path, obj_path)) {
                std::cerr << "Error: cannor compress file " << current_path / cf.path
                          << " to " << obj_path << std::endl;
            }
        }
        commit.tracked_files.push_back(cf);
    }

    // Сравнение со старым коммитом
    for (auto &newf : commit.tracked_files) {
        auto it = std::find_if(
            prev_commit.tracked_files.begin(), prev_commit.tracked_files.end(),
            [&](const CommitFile &pf) { return pf.path == newf.path; });

        if (it == prev_commit.tracked_files.end()) {
            commit.added_files.push_back(newf.path);
        } else if (it->hash != newf.hash) {
            CommitFileChange ch;
            ch.hash_before = it->hash;
            ch.hash_after = newf.hash;
            ch.path = newf.path;

            decompress_file(objects_dir / it->hash, objects_dir / "tmp.bin");

            std::fstream tmp(objects_dir / "tmp.bin", std::ios::binary);
            std::fstream f(newf.path, std::ios::binary);

            auto n1 = fs::file_size(objects_dir / "tmp.bin"),
                 n2 = fs::file_size(newf.path);

            std::vector<char> old_file(n1);
            tmp.read(old_file.data(), n1);

            std::vector<char> new_file(n2);
            f.read(new_file.data(), n2);

            ch.diff_ops = myers_diff(old_file, new_file);

            /* сериализуем диифф */
            write_diff((diffs_dir / (ch.hash_before + ".diff")).string(), ch.diff_ops);

            commit.modified_files.push_back(ch);
        }
    }

    for (auto &oldf : prev_commit.tracked_files) {
        auto it =
            std::find_if(commit.tracked_files.begin(), commit.tracked_files.end(),
                         [&](const CommitFile &nf) { return nf.path == oldf.path; });

        if (it == commit.tracked_files.end()) {
            commit.deleted_files.push_back(oldf.path);
        }
    }

    /* новый хэш = хэш автор + мессага + timestamp */
    std::string content =
        commit.author + commit.message + std::to_string(commit.timestamp);
    commit.id = xxhash_bytes(content.c_str(), content.size());

    // сериализация
    fs::path commit_file = commits_dir / (commit.id + ".bin");

    if (!commit.write_to_file(commit_file)) {
        std::cerr << "Error: cannot write commit to file " << commit_file << std::endl;
    }
    // обновляем HEAD
    std::ofstream(head_file, std::ios::trunc) << commit.id;

    return commit;
}

[[maybe_unused]] std::pair<bool, Commit> __new__gen_commit(const std::string &author,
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

    Commit commit;
    commit.author = author;
    commit.message = msg;
    commit.timestamp = std::time(nullptr);

    std::unordered_set<std::string> all_files = {}; // TODO - get_all_files();
    for (const auto &entry : fs::recursive_directory_iterator(current_path)) {
        if (fs::is_directory(entry.path())) {
            continue;
        }
        if (entry.path().string().find(".shit") != std::string::npos) {
            continue;
        }
        all_files.emplace(fs::relative(entry.path(), current_path).string());
    }

    std::unordered_set<std::string> staged = get_staged_files();
    std::unordered_set<std::string> tracked = get_tracked_files();

    for (const auto &file : all_files) {
        if (tracked.find(file) == tracked.end()) {
            tracked.emplace(file);
            staged.emplace(file);
        }
    }

    std::vector<std::string> __to_delete = {};
    for (const auto &file : tracked) {
        if (all_files.find(file) == all_files.end()) {
            __to_delete.push_back(file);
        }
    }
    for (const auto &file : __to_delete) {
        tracked.erase(file);
        staged.emplace(file);
    }

    for (const auto &file : staged) {
        auto it = std::find_if(prev_commit.tracked_files.begin(),
                               prev_commit.tracked_files.end(),
                               [&file](const CommitFile &cf) { return cf.path == file; });
        if (it != prev_commit.tracked_files.end()) {
            // Удалённый файл
            if (tracked.find(it->path) == tracked.end()) {
                commit.deleted_files.push_back(it->path);
            }
            // возможно модифицированный файл
            else {
                if (std::string hash = xxhash_file(current_path / it->path);
                    hash != it->hash) {

                    /* TODO */
                    CommitFileChange ch;
                    ch.path = it->path;
                    ch.hash_before = it->hash;
                    ch.hash_after = hash;

                    // Убедимся, что объект старой версии существует
                    fs::path old_obj = objects_dir / it->hash;
                    if (!fs::exists(old_obj)) {
                        std::cerr << "Warning: missing object for " << it->path
                                  << std::endl;
                        // Можем пропустить дифф, но всё же добавим запись
                    }

                    // Сжимаем новую версию, если её ещё нет
                    fs::path new_obj = objects_dir / hash;
                    if (!fs::exists(new_obj)) {
                        if (!compress_file(current_path / it->path, new_obj)) {
                            std::cerr << "Error: cannot compress file " << it->path
                                      << std::endl;
                        }
                    }
                    // --- читаем обе версии в память ---
                    std::vector<char> old_data, new_data;
                    try {
                        std::ifstream f_old(old_obj, std::ios::binary);
                        std::ifstream f_new(current_path / it->path, std::ios::binary);

                        if (f_old && f_new) {
                            old_data.assign(std::istreambuf_iterator<char>(f_old), {});
                            new_data.assign(std::istreambuf_iterator<char>(f_new), {});
                        }
                    } catch (...) {
                        std::cerr << "Error: failed to read file contents for diff: "
                                  << it->path << std::endl;
                    }

                    // --- создаём diff ---
                    ch.diff_ops = myers_diff(old_data, new_data);

                    // --- сериализуем diff ---
                    write_diff((diffs_dir / (ch.hash_before + ".diff")).string(),
                               ch.diff_ops);

                    // --- добавляем в commit ---
                    commit.modified_files.push_back(ch);
                }
            }
        } else {
            commit.added_files.push_back(file);
        }
    }

    commit.tracked_files = {}; /* TODO */
    std::unordered_map<std::string, std::string> prev_hash;
    prev_hash.reserve(prev_commit.tracked_files.size());
    for (const auto &cf : prev_commit.tracked_files)
        prev_hash[cf.path] = cf.hash;

    for (const auto &file : tracked) {
        CommitFile cf;
        cf.path = file;

        if (staged.find(file) != staged.end()) {
            cf.hash = xxhash_file(current_path / file);
            auto obj_path = objects_dir / cf.hash;
            if (!fs::exists(obj_path)) {
                compress_file(current_path / file, obj_path);
            }
        } else {
            /* Чекаем в prev_commit */
            if (prev_hash.find(file) != prev_hash.end()) {
                cf.hash = prev_hash.at(file);
            } else {
                cf.hash = xxhash_file(current_path / file);
                fs::path obj_path = objects_dir / cf.hash;
                if (!fs::exists(obj_path))
                    compress_file(current_path / file, obj_path);
            }
        }

        commit.tracked_files.push_back(cf);
    }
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