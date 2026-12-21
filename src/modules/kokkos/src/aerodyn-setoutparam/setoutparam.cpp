#include <cstddef>
#include <string_view>

namespace {

int compare_channel(std::string_view request, std::string_view name) {
  for (std::size_t i = 0; i < name.size(); ++i) {
    unsigned char ch = i < request.size() ? request[i] : ' ';
    if (ch >= 'a' && ch <= 'z') {
      ch -= 'a' - 'A';
    }
    const auto expected = static_cast<unsigned char>(name[i]);
    if (ch != expected) {
      return ch < expected ? -1 : 1;
    }
  }
  return 0;
}

int find_channel(std::string_view request, const char* names, int count, int width) {
  const auto compare_at = [&](int slot) {
    return compare_channel(request, {names + static_cast<std::size_t>(slot) * width,
                                     static_cast<std::size_t>(width)});
  };
  // Try the endpoints first, then search the interior as IndexCharAry does.
  int low = 0;
  int high = count - 1;
  if (compare_at(low) == 0) {
    return low;
  }
  if (compare_at(high) == 0) {
    return high;
  }
  while (high - low > 1) {
    const int mid = low + (high - low) / 2;
    const int order = compare_at(mid);
    if (order == 0) {
      return mid;
    }
    if (order > 0) {
      low = mid;
    } else {
      high = mid;
    }
  }
  return -1;
}

struct ChannelMatch {
  int slot;
  int sign;
};

ChannelMatch resolve_channel(std::string_view request, const char* names, int table_count, int table_width) {
  const char first = request.front();
  int sign = 1;
  if (first == '-' || first == '_') {
    request.remove_prefix(1);
    sign = -1;
  }
  int match = find_channel(request, names, table_count, table_width);
  if (match < 0 && (first == 'm' || first == 'M')) {
    request.remove_prefix(1);
    sign = -1;
    match = find_channel(request, names, table_count, table_width);
  }
  return {match, sign};
}

}  // namespace

// Preserve the prefix sign even for unknown or disabled nodal channels.
// Rows are one-based (zero for unknown). Fortran owns the ID mask.
extern "C" void ofk_nodal_channel_lookup(int request_count, int request_width, const char* requests,
                                        int table_count, int table_width, const char* names,
                                        int* matches, int* channel_signs) {
  for (int i = 0; i < request_count; ++i) {
    std::string_view request{requests + static_cast<std::size_t>(i) * request_width,
                             static_cast<std::size_t>(request_width)};
    const auto [slot, sign] = resolve_channel(request, names, table_count, table_width);
    matches[i] = slot + 1;
    channel_signs[i] = sign;
  }
}

extern "C" void ofk_set_out_param_lookup(int request_count, int request_width, const char* requests,
                                        int table_count, int table_width, const char* names,
                                        const int* output_indices, const int* invalid,
                                        int* matches, int* channel_signs) {
  for (int i = 0; i < request_count; ++i) {
    std::string_view request{requests + static_cast<std::size_t>(i) * request_width,
                             static_cast<std::size_t>(request_width)};
    const auto [match, sign] = resolve_channel(request, names, table_count, table_width);
    // The mask starts at Fortran index zero. Return positive table indices in
    // Fortran's indexing, zero for known disabled, and -1 for unknown names.
    if (match < 0) {
      matches[i] = -1;
      channel_signs[i] = 0;
    } else if (invalid[output_indices[match]] != 0) {
      matches[i] = 0;
      channel_signs[i] = 0;
    } else {
      matches[i] = match + 1;
      channel_signs[i] = sign;
    }
  }
}
