/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "SkiaHardwareBufferWatch.h"

#include <dlfcn.h>
#include <react/renderer/components/text/SkiaRasterCharge.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

namespace facebook::react::skia {
namespace {
constexpr size_t maxBatch = 16;
constexpr size_t maxDescriptors = 64;

struct Registration {
  int epollFd;
  std::vector<int> descriptors;
  size_t added = 0;
  bool committed = false;

  ~Registration() {
    for (size_t i = 0; i < descriptors.size(); ++i) {
      int fd = descriptors[i];
      if (!committed && i < added) {
        epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, nullptr);
      }
      close(fd);
    }
  }

  bool add(AHardwareBuffer* buffer, uint64_t token) {
    using SendHandle = int (*)(const AHardwareBuffer*, int);
    static const auto sendHandle = reinterpret_cast<SendHandle>(
        dlsym(RTLD_DEFAULT, "AHardwareBuffer_sendHandleToUnixSocket"));
    if (!buffer || !sendHandle) {
      return false;
    }
    // Allocate before receiving rights so recording their ownership cannot
    // throw.
    descriptors.reserve(descriptors.size() + maxDescriptors);
    int sockets[2];
    if (socketpair(
            AF_UNIX,
            SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK,
            0,
            sockets)) {
      return false;
    }
    alignas(cmsghdr) char control[CMSG_SPACE(maxDescriptors * sizeof(int))]{};
    char payload[8192];
    iovec iov{payload, sizeof(payload)};
    msghdr message{};
    message.msg_iov = &iov;
    message.msg_iovlen = 1;
    message.msg_control = control;
    message.msg_controllen = sizeof(control);
    auto received = sendHandle(buffer, sockets[0]) == 0
        ? recvmsg(sockets[1], &message, MSG_CMSG_CLOEXEC)
        : -1;
    close(sockets[0]);
    close(sockets[1]);
    if (received < 0) {
      return false;
    }
    const auto start = descriptors.size();
    for (auto* header = CMSG_FIRSTHDR(&message); header;
         header = CMSG_NXTHDR(&message, header)) {
      if (header->cmsg_level == SOL_SOCKET && header->cmsg_type == SCM_RIGHTS) {
        const auto n = (header->cmsg_len - CMSG_LEN(0)) / sizeof(int);
        auto* fds = reinterpret_cast<int*>(CMSG_DATA(header));
        descriptors.insert(descriptors.end(), fds, fds + n);
      }
    }
    if (!received || start == descriptors.size() ||
        (message.msg_flags & (MSG_TRUNC | MSG_CTRUNC))) {
      return false;
    }
    epoll_event event{};
    event.events = EPOLLIN | EPOLLET;
    event.data.u64 = token;
    for (size_t i = start; i < descriptors.size(); ++i) {
      if (epoll_ctl(epollFd, EPOLL_CTL_ADD, descriptors[i], &event)) {
        return false;
      }
      ++added;
    }
    return true;
  }
};
template <class Visitor>
bool visitWatches(int epollFd, Visitor visit) {
  try {
    bool valid = false;
    std::ifstream info("/proc/self/fdinfo/" + std::to_string(epollFd));
    std::string line;
    while (std::getline(info, line)) {
      if (line.compare(0, 6, "flags:") == 0)
        valid = true;
      if (line.compare(0, 4, "tfd:") != 0) {
        continue;
      }
      auto field = line.find("data:");
      if (field == std::string::npos) {
        return false;
      }
      auto start = line.find_first_not_of(" \t", field + 5);
      if (start == std::string::npos) {
        return false;
      }
      uint64_t token;
      const char* end = line.data() + line.size();
      auto result = std::from_chars(line.data() + start, end, token, 16);
      if (result.ec != std::errc{} ||
          (result.ptr != end && *result.ptr != ' ' && *result.ptr != '\t')) {
        return false;
      }
      visit(token);
    }
    return valid && info.eof() && !info.bad();
  } catch (const std::bad_alloc&) {
    return false;
  }
}

bool watchHardwareBuffers(
    int epollFd,
    AHardwareBuffer* const* buffers,
    size_t count,
    uint64_t firstToken) {
  if (epollFd < 0 || !buffers || !firstToken || !count || count > maxBatch ||
      count - 1 > UINT64_MAX - firstToken) {
    return false;
  }
  try {
    Registration registration{epollFd, {}};
    std::array<size_t, maxBatch> expected{}, seen{};
    for (size_t i = 0; i < count; ++i) {
      const auto start = registration.descriptors.size();
      if (!registration.add(buffers[i], firstToken + i)) {
        return false;
      }
      expected[i] = registration.descriptors.size() - start;
    }
    // Some kernels omit epoll registrations from fdinfo. Validate every
    // descriptor while the originating buffers and their duplicates are live.
    registration.committed =
        visitWatches(
            epollFd,
            [&](uint64_t token) {
              if (token >= firstToken && token - firstToken < count) {
                ++seen[token - firstToken];
              }
            }) &&
        expected == seen;
    return registration.committed;
  } catch (const std::bad_alloc&) {
    return false;
  }
}

struct TileWatch {
  uint64_t token;
  int surface = 0;
  size_t bytes = 0;
  bool live = false;
  const void* cacheOwner = nullptr;
  size_t cacheBytes = 0;
};

struct WatchGroup {
  int fd = -1;
  size_t pending = 0;
  std::vector<TileWatch> tiles;

  auto find(uint64_t token) {
    return std::lower_bound(
        tiles.begin(),
        tiles.end(),
        token,
        [](const TileWatch& tile, uint64_t value) {
          return tile.token < value;
        });
  }

  void closeIfEmpty() {
    if (fd >= 0 && tiles.empty()) {
      close(fd);
      fd = -1;
    }
  }
};

std::array<WatchGroup, 32> groups;
std::mutex watchMutex;
uint64_t lastToken = 0;
std::atomic<uint64_t> inFlightBytes{0};
size_t nextGroup = 0;
using Clock = std::chrono::steady_clock;
Clock::time_point nextSweep{};

// A shared bitmap's pages can outlive its Java wrapper. Match the backing
// device and inode so unrelated mappings later reusing its address do not
// count.
using Mapping = std::tuple<unsigned, unsigned, unsigned long long>;
struct MappedTile {
  TileWatch watch;
  Mapping mapping;
};
std::vector<MappedTile> mappedTiles;
bool collectingMappings = false;

template <class Visitor>
bool visitMappings(Visitor visit) {
  auto* file = std::fopen("/proc/self/maps", "re");
  if (!file)
    return false;
  char buffer[32768];
  std::setvbuf(file, buffer, _IOFBF, sizeof(buffer));
  char* line = nullptr;
  size_t capacity = 0;
  bool complete = false;
  while (getline(&line, &capacity, file) >= 0) {
    unsigned long start, end;
    unsigned major, minor;
    unsigned long long inode;
    char mode[5];
    if (std::sscanf(
            line,
            "%lx-%lx %4s %*x %x:%x %llu",
            &start,
            &end,
            mode,
            &major,
            &minor,
            &inode) != 6)
      break;
    if (inode &&
        !visit(start, end, mode[3] == 's', Mapping{major, minor, inode})) {
      complete = true;
      break;
    }
  }
  complete = !std::ferror(file) && (complete || std::feof(file));
  free(line);
  std::fclose(file);
  return complete;
}

auto findMapped(uint64_t token) {
  return std::lower_bound(
      mappedTiles.begin(),
      mappedTiles.end(),
      token,
      [](const MappedTile& tile, uint64_t value) {
        return tile.watch.token < value;
      });
}

void collectMappings() {
  struct Sample {
    Mapping mapping;
    uint64_t token;
    bool present;
  };
  uint64_t cursor = 0;
  unsigned delay = 20;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(delay));
    std::array<Sample, 256> samples;
    size_t count = 0;
    {
      std::lock_guard lock(watchMutex);
      if (!cursor &&
          std::none_of(
              mappedTiles.begin(), mappedTiles.end(), [](const MappedTile& t) {
                return t.watch.bytes && t.mapping != Mapping{};
              })) {
        collectingMappings = false;
        return;
      }
      for (auto it = findMapped(cursor); it != mappedTiles.end(); ++it) {
        if (it->mapping != Mapping{}) {
          samples[count++] = {it->mapping, it->watch.token, false};
          if (count == samples.size())
            break;
        }
      }
      if (!count && !cursor) {
        collectingMappings = false;
        return;
      }
      cursor = count == samples.size() ? samples.back().token + 1 : 0;
    }
    if (!count)
      continue;
    auto end = samples.begin() + count;
    std::sort(samples.begin(), end, [](const Sample& a, const Sample& b) {
      return a.mapping < b.mapping;
    });
    // A partial or unavailable maps read cannot prove final release. Keep the
    // entire charge and retry off the render thread.
    bool valid = visitMappings([&](auto, auto, bool, Mapping mapping) {
      auto it = std::lower_bound(
          samples.begin(), end, mapping, [](const Sample& sample, Mapping key) {
            return sample.mapping < key;
          });
      while (it != end && it->mapping == mapping)
        (it++)->present = true;
      return true;
    });
    uint64_t released = 0;
    if (valid) {
      std::lock_guard lock(watchMutex);
      for (auto it = samples.begin(); it != end; ++it) {
        if (it->present)
          continue;
        auto row = findMapped(it->token);
        if (row != mappedTiles.end() && row->watch.token == it->token) {
          released += row->watch.bytes;
          mappedTiles.erase(row);
        }
      }
      if (released)
        detail::releaseRasterCharge(inFlightBytes, released);
    }
    delay = cursor || released ? 20 : std::min(320u, delay * 2);
  }
}

void requestMappingCollection() {
  if (collectingMappings ||
      std::none_of(
          mappedTiles.begin(), mappedTiles.end(), [](const MappedTile& tile) {
            return tile.watch.bytes != 0 && tile.mapping != Mapping{};
          }))
    return;
  collectingMappings = true;
  try {
    std::thread(collectMappings).detach();
  } catch (const std::system_error&) {
    collectingMappings = false;
  }
}

void collect(WatchGroup& group) {
  if (group.fd < 0 || group.pending)
    return;
  for (auto& tile : group.tiles)
    tile.live = false;
  if (!visitWatches(group.fd, [&](uint64_t token) {
        auto it = group.find(token);
        if (it != group.tiles.end() && it->token == token)
          it->live = true;
      }))
    return;

  uint64_t released = 0;
  std::erase_if(group.tiles, [&](const TileWatch& tile) {
    if (tile.live)
      return false;
    released += tile.bytes;
    return true;
  });
  group.closeIfEmpty();
  if (released)
    detail::releaseRasterCharge(inFlightBytes, released);
}

WatchGroup* chooseGroup(size_t count) {
  WatchGroup* least = nullptr;
  WatchGroup* empty = nullptr;
  for (auto& group : groups) {
    if (group.fd < 0) {
      if (!empty)
        empty = &group;
    } else if (group.tiles.size() + count <= maxBatch) {
      return &group;
    } else if (!least || group.tiles.size() < least->tiles.size()) {
      least = &group;
    }
  }
  if (empty) {
    empty->fd = epoll_create1(EPOLL_CLOEXEC);
    if (empty->fd >= 0)
      return empty;
  }
  return least;
}
} // namespace

uint64_t openBitmapWatch() {
  std::lock_guard lock(watchMutex);
  if (lastToken == INT64_MAX)
    return 0;
  try {
    mappedTiles.push_back({{lastToken + 1}, {}});
    return ++lastToken;
  } catch (const std::bad_alloc&) {
    return 0;
  }
}

uint32_t enrollBitmapWatches(const BitmapWatchTarget* targets, size_t count) {
  if (!count || count > maxBitmapWatchBatch)
    return 0;
  struct Sample {
    uintptr_t address;
    size_t index;
    Mapping backing;
  };
  std::array<Sample, maxBitmapWatchBatch> samples;
  for (size_t i = 0; i < count; ++i) {
    // Android may tag userspace pointers on arm64.
    samples[i] = {
        static_cast<uintptr_t>(
            reinterpret_cast<uintptr_t>(targets[i].pixels) &
            0x00ffffffffffffffULL),
        i,
        {}};
  }
  auto end = samples.begin() + count;
  std::sort(samples.begin(), end, [](const Sample& a, const Sample& b) {
    return a.address < b.address;
  });
  auto next = samples.begin();
  if (!visitMappings([&](auto start, auto limit, bool shared, Mapping key) {
        while (next != end && next->address < limit) {
          auto bytes = targets[next->index].bytes;
          if (shared && start <= next->address && bytes &&
              bytes <= limit - next->address) {
            next->backing = key;
          }
          ++next;
        }
        return next != end;
      }))
    return 0;
  std::lock_guard lock(watchMutex);
  uint32_t enrolled = 0;
  for (auto it = samples.begin(); it != end; ++it) {
    if (it->backing == Mapping{})
      continue;
    auto token = targets[it->index].token;
    auto row = findMapped(token);
    if (row != mappedTiles.end() && row->watch.token == token) {
      row->mapping = it->backing;
      enrolled |= uint32_t{1} << it->index;
    }
  }
  requestMappingCollection();
  return enrolled;
}

void discardBitmapWatch(uint64_t token) {
  std::lock_guard lock(watchMutex);
  auto it = findMapped(token);
  if (it != mappedTiles.end() && it->watch.token == token && !it->watch.bytes) {
    mappedTiles.erase(it);
  }
}

uint64_t prepareHardwareBufferWatches(
    AHardwareBuffer* const* buffers,
    size_t count) {
  if (!buffers || !count || count > maxBatch)
    return 0;
  WatchGroup* group;
  uint64_t first;
  {
    std::lock_guard lock(watchMutex);
    if (lastToken > INT64_MAX - count)
      return 0;
    auto now = Clock::now();
    if (now >= nextSweep) {
      collect(groups[nextGroup++ % groups.size()]);
      nextSweep = now + std::chrono::milliseconds(4);
    }
    group = chooseGroup(count);
    if (!group)
      return 0;
    try {
      group->tiles.reserve(group->tiles.size() + count);
    } catch (const std::bad_alloc&) {
      group->closeIfEmpty();
      return 0;
    }
    first = lastToken + 1;
    for (size_t i = 0; i < count; ++i)
      group->tiles.push_back({++lastToken});
    ++group->pending;
  }
  // Export and validate outside the lock. Pending rows keep this epoll fd open.
  bool ok = watchHardwareBuffers(group->fd, buffers, count, first);
  {
    std::lock_guard lock(watchMutex);
    --group->pending;
    if (!ok) {
      auto it = group->find(first);
      group->tiles.erase(it, it + count);
      group->closeIfEmpty();
    }
  }
  return ok ? first : 0;
}

namespace {
TileWatch* findTile(uint64_t token) {
  for (auto& group : groups) {
    auto it = group.find(token);
    if (it != group.tiles.end() && it->token == token)
      return &*it;
  }
  auto it = findMapped(token);
  return it != mappedTiles.end() && it->watch.token == token ? &it->watch
                                                             : nullptr;
}

void retire(TileWatch& tile, size_t bytes) {
  assert(!tile.bytes);
  tile.cacheOwner = nullptr;
  tile.cacheBytes = 0;
  tile.bytes = bytes;
  inFlightBytes.fetch_add(bytes, std::memory_order_relaxed);
}
} // namespace

void retainInFlightHardwareBuffer(uint64_t token, int surface, size_t bytes) {
  std::lock_guard lock(watchMutex);
  if (auto* tile = findTile(token)) {
    tile->surface = surface;
    retire(*tile, bytes);
    requestMappingCollection();
  }
}

void setHardwareBufferCacheOwner(
    uint64_t token,
    const void* owner,
    int surface,
    size_t bytes) {
  std::lock_guard lock(watchMutex);
  if (auto* tile = findTile(token)) {
    tile->surface = surface;
    tile->cacheOwner = owner;
    tile->cacheBytes = bytes;
  }
}

void retireHardwareBufferCache(const void* owner) {
  std::lock_guard lock(watchMutex);
  std::erase_if(mappedTiles, [&](MappedTile& tile) {
    if (tile.watch.cacheOwner != owner)
      return false;
    if (!tile.watch.cacheBytes)
      return true;
    retire(tile.watch, tile.watch.cacheBytes);
    return false;
  });
  requestMappingCollection();
  for (auto& group : groups) {
    for (auto& tile : group.tiles) {
      if (tile.cacheOwner == owner)
        retire(tile, tile.cacheBytes);
    }
  }
}

void collectHardwareBufferWatches() {
  std::lock_guard lock(watchMutex);
  requestMappingCollection();
  for (auto& group : groups)
    collect(group);
}

uint64_t inFlightHardwareBufferBytes() {
  return inFlightBytes.load(std::memory_order_relaxed);
}

uint64_t surfaceInFlightHardwareBufferBytes(int surface) {
  if (!inFlightHardwareBufferBytes())
    return 0;
  std::lock_guard lock(watchMutex);
  uint64_t bytes = 0;
  for (const auto& group : groups) {
    for (const auto& tile : group.tiles) {
      if (tile.surface == surface)
        bytes += tile.bytes;
    }
  }
  for (const auto& tile : mappedTiles) {
    if (tile.watch.surface == surface)
      bytes += tile.watch.bytes;
  }
  return bytes;
}

} // namespace facebook::react::skia
