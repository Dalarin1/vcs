#include "commit.hpp"
#include <set>
#include <unordered_map>

/*
.shit
    HEAD <- id текущего коммита
    index.txt <- список отслеживаемых файлов
    diffs <- файлы диффов
        ...
    objects <- сжатые версии файлов
        ...
    versions <-
        ...
    commits <- сборник бинарников коммитов
        ...
*/

void vcshit_init(const std::string &dir) {
    if (fs::exists(shit_dir)) {
        std::cerr << ".shit already exists!\n";
        return;
    }

    fs::create_directories(objects_dir);
    fs::create_directories(commits_dir);
    fs::create_directories(diffs_dir);

    std::ofstream(head_file) << "";
    std::ofstream(index_file) << "";
    std::ofstream(stage_file) << "";
}

void vcshit_add_file(const std::string &filename) {
    std::string buffer = "";
    std::fstream stage = std::fstream(stage_file, std::ios::in | std::ios::binary);
    if (!stage) {
        std::cerr << "Error while opening stage file" << stage_file << std::endl;
        return;
    }

    while (std::getline(stage, buffer)) {
        if (buffer == filename) {
            std::cout << "File already added" << std::endl;
            return;
        }
    }

    stage = std::fstream(stage_file, std::ios::out | std::ios::app);
    if (stage) {
        stage << filename << std::endl;
    }

    return;
}

void vcshit_stage(const std::string &filename) {
    std::string buffer = "";
    std::fstream stage =
        std::fstream(stage_file, std::ios::in | std::ios::out | std::ios::binary);
    if (!stage) {
        std::cerr << "Error while opening stage file" << stage_file << std::endl;
        return;
    }
    while (std::getline(stage, buffer)) {
        if (buffer == filename) {
            std::cout << "File already staged" << std::endl;
            return;
        }
    }
    stage << filename << std::endl;
    return;
}

void vcshit_unstage(const std::string &filename) {
    std::string buffer = "";
    std::vector<std::string> lines;
    std::fstream stage = std::fstream(stage_file, std::ios::in | std::ios::binary);
    if (!stage) {
        std::cerr << "Error while opening stage file" << stage_file << std::endl;
        return;
    }
    while (std::getline(stage, buffer)) {
        if (buffer == filename) {
            continue;
        }
        lines.push_back(buffer);
    }
    stage.close();
    stage = std::fstream(stage_file, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!stage) {
        std::cerr << "Error while opening stage file" << stage_file << std::endl;
        return;
    }
    for (const auto &line : lines) {
        stage << line << std::endl;
    }
    return;
}

void vcshit_del_file(const std::string &filename) {
    std::ifstream in(index_file, std::ios::binary);
    if (!in) {
        std::cerr << "Cannot open index\n";
        return;
    }

    std::vector<std::string> lines;
    std::string buffer;
    bool found = false;
    size_t temp;
    while (std::getline(in, buffer)) {
        // убираем \r и пробелы
        temp = buffer.find_last_not_of(" \t\r\n");
        if (temp == std::string::npos) {
            std::cerr << "Error: found wrong file name inside index: " << buffer
                      << std::endl;
            continue;
        }
        buffer.erase(temp + 1);

        if (buffer == filename) {
            found = true;
            continue;
        }

        if (!buffer.empty())
            lines.push_back(buffer);
    }

    if (!found) {
        std::cerr << "File not tracked: " << filename << std::endl;
        return;
    }

    std::ofstream out(index_file, std::ios::trunc | std::ios::binary);
    if (!out) {
        std::cerr << "Error with file" << index_file << std::endl;
        return;
    }
    for (const auto &line : lines) {
        out << line << std::endl;
    }
}

inline void vcshit_commit(const std::string &author, const std::string &msg) {
    gen_commit(author, msg);
}
inline void vcshit_print_commit(const std::string &id) {
    Commit commit;
    commit.load_from_file(commits_dir / (id + ".bin"));
    commit.print();
}

void resolve_add(const std::string &filename) {
    // shit add .
    if (filename == ".") {
        for (const auto &entry : fs::recursive_directory_iterator(current_path)) {
            // пропускаем .shit
            if (entry.path().string().find(".shit") != std::string::npos)
                continue;

            if (entry.is_regular_file()) {
                fs::path rel = fs::relative(entry.path(), current_path);
                vcshit_add_file(rel.string());
            }
        }
        return;
    }

    fs::path base = fs::current_path() / filename;
    // директория
    if (fs::exists(base) && fs::is_directory(base)) {
        for (const auto &entry : fs::recursive_directory_iterator(base)) {
            if (entry.is_regular_file()) {
                fs::path rel = fs::relative(entry.path(), current_path);
                vcshit_add_file(rel.string());
            }
        }
        return;
    }

    // обычный файл
    if (fs::exists(base) && fs::is_regular_file(base)) {
        vcshit_add_file(filename);
        return;
    }

    std::cerr << "Path not found: " << filename << '\n';
}

bool inline vcshit_compress(const char *src, const char *dest) {
    if (fs::is_directory(src)) {
        return compress_dir(src, dest);
    }
    return compress_file(src, dest);
}

void vcshit_status() {
    auto all_files = collect_all_files(current_path);
    auto tracked_files = get_tracked_files();
    auto staged_files = get_staged_files();

    Commit latest;
    if (!get_current_commit_id().empty()) {
        if (!latest.load_from_file(commits_dir / (get_current_commit_id() + ".bin"))) {
            std::cerr << "Error: unable to load commit "
                      << commits_dir / (get_current_commit_id() + ".bin") << std::endl;
            // return;
        }
    }
    std::unordered_map<std::string, std::string> prev_commit_lookup;
    latest.get_tracked_files_hash_lookup(prev_commit_lookup);

    update_working_directory_state(tracked_files, staged_files, all_files,
                                   prev_commit_lookup);

    Commit mock_commit;
    update_commit_diff_state(mock_commit, tracked_files, staged_files, prev_commit_lookup,
                             current_path, objects_dir, diffs_dir);

    if (staged_files.size() > 0) {
        std::cout << "Staged to commit: ";
        for (const auto &file : staged_files) {
            std::cout << "\t" << ANSI_GREEN << file << ANSI_RESET << "\n";
        }
    }
    if (mock_commit.added_files.size() > 0) {
        std::cout << "Unstaged Added files: ";
        for (const auto &file : mock_commit.added_files) {
            if (staged_files.find(file) == staged_files.end())
                std::cout << "\t" << ANSI_RED << file << ANSI_RESET << "\n";
        }
    }
    if (mock_commit.deleted_files.size() > 0) {
        std::cout << "Unstaged Deleted files: ";
        for (const auto &file : mock_commit.added_files) {
            if (staged_files.find(file) == staged_files.end())
                std::cout << "\t" << ANSI_RED << file << ANSI_RESET << "\n";
        }
    }
    if (mock_commit.modified_files.size() > 0) {
        std::cout << "Unstaged Modified files: ";
        for (const auto &file : mock_commit.added_files) {
            if (staged_files.find(file) == staged_files.end())
                std::cout << "\t" << ANSI_RED << file << ANSI_RESET << "\n";
        }
    }
}

void vcshit_restore_file(const std::string &filename) {
    const std::string current_commit_id = get_current_commit_id();
    if (current_commit_id.empty()) {
        std::cerr << "Error: HEAD not found — no commits exist.\n";
        return;
    }

    Commit cc;
    if (!cc.load_from_file(commits_dir / (current_commit_id + ".bin"))) {
        std::cerr << "Error: unable to load commit " << current_commit_id << std::endl;
        return;
    }
    if (!cc.parent_id.empty())
        cc.load_from_file(commits_dir / (cc.parent_id + ".bin"));

    auto it = std::find_if(cc.tracked_files.begin(), cc.tracked_files.end(),
                           [&](const CommitFile &cf) { return cf.path == filename; });

    if (it == cc.tracked_files.end()) {
        std::cerr << "Error: file \"" << filename << "\" not found in commit "
                  << current_commit_id << std::endl;
        return;
    }

    const fs::path src = objects_dir / it->hash;
    const fs::path dst = current_path / filename;

    if (!fs::exists(src)) {
        std::cerr << "Error: object file " << src << " not found.\n";
        return;
    }
    if (dst.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(dst.parent_path(), ec);
        if (ec) {
            std::cerr << "Error: cannot create directories for " << dst << " ("
                      << ec.message() << ")\n";
            return;
        }
    }

    if (!decompress_file(src, dst)) {
        std::cerr << "Error: cannot decompress " << src << " → " << dst << std::endl;
        return;
    }
}

void vcshit_restore_file(const std::string &filename, const std::string &commit_id) {
    Commit c;
    if (!c.load_from_file(commits_dir / (commit_id + ".bin"))) {
        std::cerr << ANSI_RED << "Error" << ANSI_RESET << ": unable to load commit "
                  << commit_id << std::endl;
        return;
    }

    auto it =
        std::find_if(c.tracked_files.begin(), c.tracked_files.end(),
                     [&filename](const CommitFile &cf) { return cf.path == filename; });
    if (it == c.tracked_files.end()) {
        std::cerr << ANSI_RED << "Error" << ANSI_RESET << ": file " << filename
                  << " was not tracked in commit " << commit_id << std::endl;
        return;
    }

    const fs::path src = objects_dir / it->hash;
    const fs::path dst = current_path / filename;

    if (!fs::exists(src)) {
        std::cerr << "Error: object file " << src << " not found.\n";
        return;
    }
    if (dst.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(dst.parent_path(), ec);
        if (ec) {
            std::cerr << "Error: cannot create directories for " << dst << " ("
                      << ec.message() << ")\n";
            return;
        }
    }

    if (!decompress_file(src, dst)) {
        std::cerr << "Error: cannot decompress " << src << " → " << dst << std::endl;
        return;
    }
}

void vcshit_revert(const std::string &commit_id, bool preserve_files = true) {
    if (preserve_files) {
        Commit c;
        c.id = "revert";
        c.parent_id = get_current_commit_id();

        for (const auto &entry : fs::recursive_directory_iterator(current_path)) {
            if (entry.path().string().find(".shit") != std::string::npos)
                continue;
            c.tracked_files.emplace_back(
                fs::relative(entry.path(), current_path).string(),
                xxhash_file(entry.path()));
            compress_file(entry.path(), objects_dir / c.tracked_files.back().hash);
        }
        c.write_to_file(commits_dir / (c.id + ".bin"));
    }

    fs::path target_commit_path = commits_dir / (commit_id + ".bin");
    if (!fs::exists(target_commit_path)) {
        std::cerr << "Error: Commit " << commit_id << " not found" << std::endl;
        return;
    }

    Commit target;
    if (!target.load_from_file(target_commit_path)) {
        std::cerr << "Error: cannot load commit from file " << target_commit_path
                  << std::endl;
        return;
    }

    for (auto &path : fs::recursive_directory_iterator(current_path)) {
        if (path.path().string().find(".shit") != std::string::npos)
            continue;
        try {
            fs::remove_all(path);
        } catch (const fs::filesystem_error &e) {
            std::cerr << "Cannot remove " << path << ": " << e.what() << "\n";
        }
    }

    for (auto &f : target.tracked_files) {
        fs::path dest_path = current_path / f.path;
        fs::create_directories(dest_path.parent_path());

        fs::path obj_path = objects_dir / f.hash;
        if (!fs::exists(obj_path)) {
            std::cerr << "Missing object for file " << f.path << " (" << f.hash << ")"
                      << std::endl;
            continue;
        }

        if (!decompress_file(obj_path, dest_path)) {
            std::cerr << "Failed to restore file " << f.path << std::endl;
        }
    }

    std::ofstream(head_file, std::ios::trunc) << commit_id;

    std::ofstream(index_file, std::ios::trunc).close();
    std::ofstream idx(index_file);
    for (auto &f : target.tracked_files)
        idx << f.path << "\n";

    std::cout << "Reverted to commit " << commit_id << std::endl;
}

/* TODO */
void vscshit_print_commit_history() {
    auto history = commit_history();
    for (auto &c : history)
        c.print();
}

int main(int argc, char *argv[]) {
#ifdef _WIN32
    enable_vt_mode();
#endif

    if (argc > 1) {
        std::string arg1 = std::string(argv[1]);

        if (arg1 == "init") {
            vcshit_init(fs::current_path().string());
            return 0;
        }
        if (arg1 == "add") {
            if (argc > 2) {
                resolve_add(std::string(argv[2]));
                return 0;
            }
            std::cerr << "Need to specify file";
        }
        if (arg1 == "delete") {
            if (argc > 2) {
                vcshit_del_file(std::string(argv[2]));
                return 0;
            }
            std::cerr << "Need to specify file";
        }
        if (arg1 == "commit") {
            if (argc > 3) {
                vcshit_commit(std::string(argv[2]), std::string(argv[3]));
                return 0;
            }
            std::cerr << "Commit: shit commit <author> <message>";
        }
        if (arg1 == "revert") {
            if (argc > 2) {
                vcshit_revert(std::string(argv[2]));
                return 0;
            }
            std::cerr << "Need to specify commit id";
        }
        if (arg1 == "compress") {
            if (argc > 3) {
                bool success = vcshit_compress(argv[2], argv[3]);
                if (!success) {
                    std::cerr << "Error while compressing file " << argv[2] << std::endl;
                }
                return 0;
            }
            std::cerr << "Need to specify <src> and <dest> files";
        }
        if (arg1 == "log") {
            if (argc > 2) {
                if (std::string(argv[2]) == "--full") {
                    vscshit_print_commit_history();
                    return 0;
                }
                vcshit_print_commit(std::string(argv[2]));
                return 0;
            }
            std::cerr << "Need to specify commit id";
        }
        if (arg1 == "print_diff") {
            if (argc > 2) {
                print_diff_colored(
                    read_diff((diffs_dir / (std::string(argv[2]) + ".diff")).string()));
                return 0;
            }
            std::cerr << "Need to specify diff id";
        }

        if (arg1 == "status") {
            vcshit_status();
            return 0;
        }
        if (arg1 == "restore") {
            if (argc == 3) {
                vcshit_restore_file(std::string(argv[2]));
            }
            if (argc == 4) {
                vcshit_restore_file(std::string(argv[2]), std::string(argv[3]));
            }
            return 0;
        }
        if (arg1 == "-h") {
            std::cout
                << "shit commit <version> \nshit revert <version> \nshit compress <src> "
                   "<dest> \nshit comvers <version> \ndiff <file a> <file b> \n"
                << std::endl;
        }
    }
    return 0;
}
