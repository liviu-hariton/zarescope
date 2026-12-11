// SPDX-License-Identifier: GPL-3.0-or-later

#include "online/TileService.h"

#include <algorithm>

namespace zarescope::online {

namespace {

constexpr auto kRetryAfter = std::chrono::minutes(5);

}  // namespace

TileService::TileService(Options options)
    : m_store(std::move(options.directory), std::move(options.urlTemplate),
              std::move(options.fetch)),
      m_now(std::move(options.now)) {
    for (int i = 0; i < std::max(1, options.workers); ++i) {
        m_workers.emplace_back([this] { work(); });
    }
}

TileService::~TileService() {
    {
        const std::scoped_lock lock(m_mutex);
        m_stop = true;
        m_pending.clear();
    }
    m_wake.notify_all();
    for (std::thread& worker : m_workers) {
        worker.join();
    }
}

void TileService::want(const std::vector<TileKey>& keys) {
    {
        const std::scoped_lock lock(m_mutex);
        const SysTime now = m_now();
        m_pending.clear();
        for (const TileKey& key : keys) {
            if (m_inFlight.contains(key) ||
                std::ranges::any_of(m_ready, [&](const auto& r) { return r.first == key; })) {
                continue;
            }
            if (const auto failed = m_failedUntil.find(key);
                failed != m_failedUntil.end() && now < failed->second) {
                continue;
            }
            m_pending.push_back(key);
        }
    }
    m_wake.notify_all();
}

std::vector<std::pair<TileKey, RgbaImage>> TileService::takeReady() {
    const std::scoped_lock lock(m_mutex);
    return std::exchange(m_ready, {});
}

std::string TileService::lastError() const {
    const std::scoped_lock lock(m_mutex);
    return m_error;
}

void TileService::work() {
    for (;;) {
        TileKey key;
        {
            std::unique_lock lock(m_mutex);
            m_wake.wait(lock, [this] { return m_stop || !m_pending.empty(); });
            if (m_stop) {
                return;
            }
            key = m_pending.front();
            m_pending.pop_front();
            m_inFlight.insert(key);
        }
        const SysTime now = m_now();
        TileResult result = m_store.get(key, now);
        std::optional<RgbaImage> image;
        if (result.png) {
            image = decodePng(*result.png);
            if (!image && result.error.empty()) {
                result.error = "a tile couldn't be decoded";
            }
        }
        const std::scoped_lock lock(m_mutex);
        m_inFlight.erase(key);
        if (image) {
            m_ready.emplace_back(key, std::move(*image));
            m_failedUntil.erase(key);
        } else {
            m_failedUntil[key] = now + kRetryAfter;
        }
        if (!result.error.empty()) {
            m_error = result.error;
        } else if (result.fetched || image) {
            m_error.clear();
        }
    }
}

}  // namespace zarescope::online
