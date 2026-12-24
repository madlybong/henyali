#include "henyali/merge/three_way_merge.hpp"
#include "henyali/model/vault_document.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 2) return 0;
    const size_t split = size / 2;
    try {
        const std::string_view s1(reinterpret_cast<const char*>(data), split);
        const std::string_view s2(reinterpret_cast<const char*>(data + split), size - split);
        const auto d1 = henyali::model::deserialize_document(s1);
        const auto d2 = henyali::model::deserialize_document(s2);
        (void)henyali::merge::three_way_merge(std::nullopt, d1, d2);
    } catch (const std::exception&) {
        // Expected on invalid JSON inputs
    }
    return 0;
}
