#pragma once

#include <string>

namespace gnss {

bool isGzip(const std::string &data);

// Decompresses a single-member gzip stream (RINEX .gz files).
bool gunzip(const std::string &in, std::string &out, std::string *error);

} // namespace gnss
