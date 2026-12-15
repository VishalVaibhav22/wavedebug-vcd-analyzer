#pragma once

#include <filesystem>
#include <fstream>
#include <string>

inline std::string writeTempFile(const std::string& name, const std::string& text) {
    std::filesystem::path p = std::filesystem::temp_directory_path() / name;
    std::ofstream out(p, std::ios::binary);
    out << text;
    return p.string();
}
