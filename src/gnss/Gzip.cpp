#include "Gzip.h"

#include "tinf.h"

#include <cstdint>

namespace gnss {

bool isGzip(const std::string &data)
{
    return data.size() >= 18 && static_cast<unsigned char>(data[0]) == 0x1f && static_cast<unsigned char>(data[1]) == 0x8b;
}

bool gunzip(const std::string &in, std::string &out, std::string *error)
{
    if (!isGzip(in)) {
        if (error)
            *error = "not a gzip stream";
        return false;
    }
    const unsigned char *p = reinterpret_cast<const unsigned char *>(in.data());
    const size_t n = in.size();
    const uint32_t isize = static_cast<uint32_t>(p[n - 4]) | (static_cast<uint32_t>(p[n - 3]) << 8)
        | (static_cast<uint32_t>(p[n - 2]) << 16) | (static_cast<uint32_t>(p[n - 1]) << 24);
    if (isize == 0 || isize > 256u * 1024u * 1024u) {
        if (error)
            *error = "gzip stream has an implausible size";
        return false;
    }
    static const bool initialised = [] {
        tinf_init();
        return true;
    }();
    (void)initialised;

    out.assign(isize, '\0');
    unsigned int destLen = isize;
    const int r = tinf_gzip_uncompress(&out[0], &destLen, in.data(), static_cast<unsigned int>(n));
    if (r != TINF_OK || destLen != isize) {
        out.clear();
        if (error)
            *error = "gzip data is corrupt or truncated";
        return false;
    }
    return true;
}

} // namespace gnss
