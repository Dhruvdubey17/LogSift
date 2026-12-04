// Timestamps: takes text that starts with YYYY-MM-DDTHH:MM:SS or YYYY-MM-DD HH:MM:SS and gives back
// its seconds since 1970-01-01, read as UTC. Used for timestamps in queries and at line starts.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

// Empty when the text doesn't start with a timestamp, or when it names a date or time that doesn't
// exist. Anything after the timestamp, such as ".123Z", is ignored.
std::optional<std::int64_t> utc_seconds(std::string_view text);
