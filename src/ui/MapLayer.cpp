// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/MapLayer.h"

#include <imgui.h>
#include <imgui_internal.h>  // RegisterUserTexture, ImTextureDataQueueUpload (user textures)

#include <algorithm>
#include <cmath>

namespace zarescope::ui {

namespace {

constexpr size_t kSlots = 64;
constexpr int kPieces = 4;  // per tile side
// How strongly a tile's darkness pulls towards the ink: OSM's land is near
// white (darkness ~0.06), water ~0.2, labels ~0.7. 0.8 keeps land at the
// paper, water and roads faint and labels legible but quieter than the
// aircraft's.
constexpr float kInkGain = 0.8F;

uint8_t channel(ImU32 color, int shift) { return static_cast<uint8_t>((color >> shift) & 0xFFU); }

}  // namespace

void tintTile(const std::vector<uint8_t>& rgba, uint32_t* out, size_t pixelCount, ImU32 paper,
              ImU32 ink) {
    for (size_t i = 0; i < pixelCount; ++i) {
        const uint8_t* p = &rgba[i * 4];
        // Rec. 709 luma from the sRGB bytes: close enough for a backdrop.
        const float lightness = (0.2126F * p[0] + 0.7152F * p[1] + 0.0722F * p[2]) / 255.0F;
        const float t = std::clamp((1.0F - lightness) * kInkGain, 0.0F, 1.0F);
        uint32_t pixel = 0xFF000000U;
        for (int shift = 0; shift < 24; shift += 8) {
            const float mixed =
                static_cast<float>(channel(paper, shift)) +
                (static_cast<float>(channel(ink, shift)) - channel(paper, shift)) * t;
            pixel |= static_cast<uint32_t>(std::lround(mixed)) << shift;
        }
        out[i] = pixel;
    }
}

MapLayer::MapLayer() : m_slots(kSlots) {}

MapLayer::~MapLayer() {
    // As SpectrumView: the renderer frees the GPU copies at shutdown; this
    // takes the textures off ImGui's list (needs the ImGui context).
    for (Slot& slot : m_slots) {
        if (slot.texture) {
            ImGui::UnregisterUserTexture(slot.texture.get());
        }
    }
}

MapLayer::Slot* MapLayer::slotFor(const online::TileKey& key) {
    for (Slot& slot : m_slots) {
        if (slot.filled && slot.key == key) {
            return &slot;
        }
    }
    return nullptr;
}

MapLayer::Slot& MapLayer::freeSlot(const std::vector<online::TileKey>& onScreen) {
    // An empty slot, else the one unused longest that isn't on screen, else
    // the one unused longest.
    Slot* best = nullptr;
    for (Slot& slot : m_slots) {
        if (!slot.filled) {
            return slot;
        }
        const bool visible = std::ranges::find(onScreen, slot.key) != onScreen.end();
        if (visible) {
            continue;
        }
        if (best == nullptr || slot.lastUsed < best->lastUsed) {
            best = &slot;
        }
    }
    if (best == nullptr) {
        best = &*std::ranges::min_element(m_slots, {}, &Slot::lastUsed);
    }
    return *best;
}

void MapLayer::paint(Slot& slot, ImU32 paper, ImU32 ink) {
    if (!slot.texture) {
        slot.texture = std::make_unique<ImTextureData>();
        slot.texture->Create(ImTextureFormat_RGBA32, online::kTileSize, online::kTileSize);
        ImGui::RegisterUserTexture(slot.texture.get());
    }
    tintTile(slot.source, static_cast<uint32_t*>(slot.texture->GetPixels()),
             static_cast<size_t>(online::kTileSize) * online::kTileSize, paper, ink);
    slot.paper = paper;
    slot.ink = ink;
    if (slot.texture->Status != ImTextureStatus_WantCreate) {
        ImTextureDataQueueUpload(slot.texture.get(), 0, 0, online::kTileSize, online::kTileSize);
    }
}

void MapLayer::draw(UiKit& ui, online::TileService& service, ImVec2 min, ImVec2 max,
                    const adsb::LatLon& centre, double kmPerPixel, const Projection& project) {
    ++m_frame;
    const int z = online::zoomFor(centre.latDeg, kmPerPixel);
    const std::vector<online::TileKey> onScreen = online::tilesAround(
        centre, (max.x - min.x) * 0.5 * kmPerPixel, (max.y - min.y) * 0.5 * kmPerPixel, z);
    const ImU32 paper = ui.color("bg/surface");
    const ImU32 ink = ui.color("text/disabled");

    // What arrived: into a slot each (tiles of another size are skipped).
    for (auto& [key, image] : service.takeReady()) {
        if (image.width != online::kTileSize || image.height != online::kTileSize ||
            slotFor(key) != nullptr) {
            continue;
        }
        Slot& slot = freeSlot(onScreen);
        slot.key = key;
        slot.filled = true;
        slot.lastUsed = m_frame;
        slot.source = std::move(image.pixels);
        paint(slot, paper, ink);
    }

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.PushClipRect(min, max, true);
    std::vector<online::TileKey> missing;
    for (const online::TileKey& key : onScreen) {
        Slot* slot = slotFor(key);
        if (slot == nullptr) {
            missing.push_back(key);
            continue;
        }
        slot->lastUsed = m_frame;
        if (slot->paper != paper || slot->ink != ink) {
            paint(*slot, paper, ink);  // the theme changed
        }
        // The tile in kPieces × kPieces quads, each corner projected.
        std::array<std::array<ImVec2, kPieces + 1>, kPieces + 1> corners{};
        for (int i = 0; i <= kPieces; ++i) {
            for (int j = 0; j <= kPieces; ++j) {
                const double step = 1.0 / kPieces;
                corners[i][j] =
                    project(online::tilePosition(key.x + i * step, key.y + j * step, key.z));
            }
        }
        const ImTextureRef texture = slot->texture->GetTexRef();
        for (int i = 0; i < kPieces; ++i) {
            for (int j = 0; j < kPieces; ++j) {
                const float u0 = static_cast<float>(i) / kPieces;
                const float u1 = static_cast<float>(i + 1) / kPieces;
                const float v0 = static_cast<float>(j) / kPieces;
                const float v1 = static_cast<float>(j + 1) / kPieces;
                drawList.AddImageQuad(texture, corners[i][j], corners[i + 1][j],
                                      corners[i + 1][j + 1], corners[i][j + 1], ImVec2(u0, v0),
                                      ImVec2(u1, v0), ImVec2(u1, v1), ImVec2(u0, v1));
            }
        }
    }
    drawList.PopClipRect();
    // Ask when the list changes, and again every 30 s while tiles are
    // missing, so one that failed is tried once the service allows (it skips
    // what's under way or failed in the last 5 minutes).
    const auto now = std::chrono::steady_clock::now();
    if (missing != m_asked || (!missing.empty() && now - m_askedAt > std::chrono::seconds(30))) {
        m_asked = missing;
        m_askedAt = now;
        service.want(missing);
    }
}

bool MapLayer::drawCredit(UiKit& ui, ImVec2 max, const std::string& error) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const std::string_view text = ui.tr(StringId::MapCredit);
    const ImVec2 size = ui.textSize(TypeRole::MonoSmall, text);
    const float pad = ui.spacing("8");
    const ImVec2 at(max.x - size.x - pad, max.y - size.y - pad);
    ImGui::SetCursorScreenPos(at);
    ImGui::InvisibleButton("##mapCredit", size);
    const bool hovered = ImGui::IsItemHovered();
    // On a small plate of the radar's own background, so it reads over any tile.
    drawList.AddRectFilled(ImVec2(at.x - 4.0F, at.y - 2.0F),
                           ImVec2(max.x - pad + 4.0F, max.y - pad + 2.0F), ui.color("bg/surface"),
                           ui.radius("xs"));
    ui.drawText(drawList, TypeRole::MonoSmall, at,
                ui.color(hovered ? "text/primary" : "text/secondary"), text);
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        drawList.AddLine(ImVec2(at.x, at.y + size.y), ImVec2(at.x + size.x, at.y + size.y),
                         ui.color("text/primary"), ui.border());
    }
    std::string tip(ui.tr(StringId::TipMap));
    if (!error.empty()) {
        tip += "\n\n" + ui.trf(StringId::MapError, error);
    }
    UiKit::tooltip(tip);
    return ImGui::IsItemClicked(ImGuiMouseButton_Left);
}

}  // namespace zarescope::ui
