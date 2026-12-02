#include "menu.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace rez {

ImFont* Fonts::RasterFont(ImFont* style, float pixels) const {
    const auto& sizes = raster[style == icons ? 3 : style == display ? 2 : style == semibold ? 1 : 0];
    const auto match = std::lower_bound(sizes.begin(), sizes.end(), pixels,
        [](const ImFont* candidate, float size) { return candidate->FontSize < size; });
    if (match == sizes.end()) return sizes.back();
    if (match == sizes.begin()) return *match;
    const auto* lower = *(match - 1);
    return pixels - lower->FontSize < (*match)->FontSize - pixels ? *(match - 1) : *match;
}

namespace {

constexpr ImU32 ink = IM_COL32(27, 27, 29, 255);
constexpr ImU32 muted = IM_COL32(82, 83, 89, 255);
constexpr ImU32 paper = IM_COL32(254, 254, 254, 255);
constexpr ImU32 shell = IM_COL32(227, 227, 227, 255);
constexpr ImU32 panel = IM_COL32(240, 240, 240, 255);
constexpr ImU32 wash = IM_COL32(238, 238, 238, 255);
constexpr ImU32 slate = IM_COL32(77, 82, 97, 255);
constexpr ImU32 blue = IM_COL32(56, 107, 242, 255);
constexpr ImU32 green = IM_COL32(27, 163, 118, 255);

constexpr const char* gear = "\xef\x80\x93";
constexpr const char* monitor = "\xef\x8e\x90";
constexpr const char* globe = "\xef\x82\xac";
constexpr const char* flag = "\xef\x80\xa4";
constexpr const char* bolt = "\xef\x83\xa7";
constexpr const char* cloud = "\xef\x83\x82";
constexpr const char* grid = "\xef\x80\x89";
constexpr const char* eye = "\xef\x81\xae";
constexpr const char* user = "\xef\x80\x87";
constexpr const char* check = "\xef\x80\x8c";
constexpr const char* plus = "\xef\x81\xa7";
constexpr const char* squarePlus = "\xef\x83\xbe";
constexpr const char* cross = "\xef\x80\x8d";
constexpr const char* pin = "\xef\x8f\x85";
constexpr const char* bell = "\xef\x83\xb3";
constexpr const char* lock = "\xef\x80\xa3";
constexpr const char* music = "\xef\x80\x81";

enum Page { Home, Hud, Aim, Visuals, World, Marks, Miscellaneous, Configs, Plugins, Community, Settings };
constexpr const char* pageNames[]{"Home", "HUD", "Aim", "Visuals", "World", "Marks",
    "Miscellaneous", "Configs", "Plugins", "Community", "Settings"};
constexpr const char* pageIcons[]{"\xef\x80\x95", monitor, "\xef\x81\x9b", eye, globe, flag,
    gear, cloud, grid, "\xef\x82\x86", gear};
constexpr Page sidebarOrder[]{Home, Aim, Visuals, World, Miscellaneous, Hud, Marks, Configs, Plugins, Community};

using Color = std::array<float, 4>;
struct Module {
    const char* name;
    const char* detail;
    bool on = false;
    int layout = 0;
    int anchor = 7;
    float offsetX = 0, offsetY = 0, scale = 100, opacity = 100;
    int background = 0;
    Color color{.220f, .420f, .949f, 1.f};
    std::array<bool, 6> toggles{true, false, false, false, true, false};
    float value = 25;
};

using Modules = std::vector<Module>;
using ModulePages = std::array<Modules, Miscellaneous - Hud + 1>;
ModulePages DefaultModules() {
    return {{
        {{"Watermark", "Client name and frame rate in the corner"},
         {"Armor Status", "Armor and item durability next to the hotbar"},
         {"Potion Effects", "Active effects and remaining time"},
         {"Coordinates", "Position, direction, and biome"},
         {"Keystrokes", "Pressed keys and mouse buttons"},
         {"Speedometer", "Current speed in blocks per second"},
         {"Target HUD", "Health and armor of the selected target"},
         {"Compass", "Cardinal directions at the top of the screen"},
         {"Radar", "Minimap of nearby players and mobs"},
         {"Hotkeys", "Module shortcuts and their current states"},
         {"Staff List", "Online server staff"},
         {"Music Player", "Current track and playback controls"},
         {"Inventory", "Inventory items at a glance"},
         {"Session", "Session statistics"}},
        {},
        {},
        {},
        {{"Waypoints", "Saved points on the map"},
         {"Death Mark", "Most recent death location"},
         {"Player Marks", "Marked players"},
         {"Distance Labels", "Distance to saved points"}},
        {}
    }};
}

constexpr const char* chips[]{"FPS", "Ping", "TPS", "CPS", "Coordinates", "Direction", "Biome",
    "Time", "Speed", "Armor Status", "Potion Effects", "Keystrokes"};
struct Preset {
    std::string name;
    ModulePages modules;
    std::array<bool, std::size(chips)> info;
};
struct State {
    ModulePages modules = DefaultModules();
    std::array<bool, std::size(chips)> info{};
    std::array<bool, 4> installed{true, false, false, false};
    std::vector<Preset> presets;
    Page page = Home;
    int selected = -1;
    int banner = 0;
    int configTab = 0, pluginTab = 0, category = 0;
    bool collapsed = false, visible = true, showcase = false;
    bool lockHud = false;
    bool reduceMotion = false;
    float leftWidth = 158, rightWidth = 0;
    ImVec2 move{};
    std::array<ImVec2, 14> hudDrag{};
    std::string toast;
    std::string toastDetail;
    double toastUntil = 0;
    bool toastGood = true;
    char configName[52] = "My config";
    char pluginName[52]{};
    char markName[52] = "Spawn";
    std::vector<std::string> marks;
    std::vector<std::string> published;
};

void Notify(State& state, const char* title, const char* description, bool good = true) {
    state.toast = title;
    state.toastDetail = description;
    state.toastGood = good;
    state.toastUntil = ImGui::GetTime() + 2.6;
}

struct View {
    const Fonts& fonts;
    ImDrawList* draw;
    ImVec2 origin;
    float scale;
    ImVec2 At(float x, float y) const { return {origin.x + x * scale, origin.y + y * scale}; }
    ImVec2 Size(float w, float h) const { return {w * scale, h * scale}; }
    float Measure(const char* label, float size, ImFont* font = nullptr) const {
        const float pixels = std::max(6.f, std::round(size * scale));
        font = fonts.RasterFont(font ? font : fonts.regular, pixels);
        return font->CalcTextSizeA(pixels, 10000, 0, label).x / scale;
    }
    void Box(float x, float y, float w, float h, ImU32 color, float radius = 0) const {
        draw->AddRectFilled(At(x, y), At(x + w, y + h), color, radius * scale);
    }
    void Outline(float x, float y, float w, float h, ImU32 color, float radius = 0, float thickness = 1) const {
        draw->AddRect(At(x, y), At(x + w, y + h), color, radius * scale, 0, thickness * scale);
    }
    void Line(float x, float y, float tx, float ty, ImU32 color, float thickness = 1) const {
        draw->AddLine(At(x, y), At(tx, ty), color, thickness * scale);
    }
    void Dot(float x, float y, float radius, ImU32 color) const {
        draw->AddCircleFilled(At(x, y), radius * scale, color);
    }
    void Text(float x, float y, const char* label, float size = 12, ImU32 color = ink,
              ImFont* font = nullptr) const {
        const float pixels = std::max(6.f, std::round(size * scale));
        const ImVec2 p = At(x, y);
        draw->AddText(fonts.RasterFont(font ? font : fonts.regular, pixels), pixels,
                      {std::round(p.x), std::round(p.y)}, color, label);
    }
    void Icon(float x, float y, const char* glyph, float size = 11, ImU32 color = muted) const {
        Text(x, y, glyph, size, color, fonts.icons);
    }
    void Center(float x, float y, float w, float h, const char* label, float size, ImU32 color,
                ImFont* font = nullptr) const {
        Text(x + (w - Measure(label, size, font)) * .5f, y + (h - size) * .5f, label, size, color, font);
    }
    void Clip(float x, float y, float w, float h) const {
        draw->PushClipRect(At(x, y), At(x + w, y + h), true);
    }
    void Shadow(float x, float y, float w, float h, float radius, int extent, float opacity = 1) const {
        for (int step = extent; step > 0; step -= 2) {
            const float spread = float(step);
            const int alpha = int((2.0f + 4.8f * std::pow(1 - spread / float(extent), 2.f)) * opacity);
            Box(x - spread, y - spread + extent * .40f, w + 2 * spread, h + 2 * spread,
                IM_COL32(34, 34, 34, alpha), radius + spread);
        }
    }
    bool Hit(const char* id, float x, float y, float w, float h,
             ImGuiButtonFlags flags = ImGuiButtonFlags_EnableNav) const {
        ImGui::SetCursorScreenPos(At(x, y));
        const bool pressed = ImGui::InvisibleButton(id, Size(w, h), flags);
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        return pressed;
    }
    void Focus(float x, float y, float w, float h, float radius) const {
        if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
            Outline(x, y, w, h, blue, radius, 1.3f);
    }
};

bool Button(const View& v, const char* label, float x, float y, float w, float h,
            bool active = false, const char* icon = nullptr, ImU32 selected = slate, ImU32 idle = wash) {
    const bool click = v.Hit(label, x, y, w, h);
    const bool hovered = ImGui::IsItemHovered();
    const ImU32 color = active ? paper : hovered ? ink : muted;
    v.Box(x, y, w, h, active ? selected : hovered ? IM_COL32(225, 225, 225, 255) : idle, h * .46f);
    if (icon) {
        const float length = v.Measure(label, 9.5f, v.fonts.semibold);
        const float start = (w - length - 14) * .5f;
        v.Icon(x + start, y + (h - 9) * .5f, icon, 9, color);
        v.Text(x + start + 14, y + (h - 9.5f) * .5f, label, 9.5f, color, v.fonts.semibold);
    } else {
        v.Center(x, y, w, h, label, 9.5f, color, v.fonts.semibold);
    }
    v.Focus(x, y, w, h, h / 2);
    return click;
}

bool IconButton(const View& v, const char* id, const char* glyph,
                float x, float y, float w, float h, bool active = false, bool plain = false) {
    const bool click = v.Hit(id, x, y, w, h);
    if (!plain || ImGui::IsItemHovered())
        v.Box(x, y, w, h, active ? slate : ImGui::IsItemHovered() ? shell : wash, 7);
    const float size = w >= 20 ? 10.f : 9.f;
    v.Center(x, y, w, h, glyph, size, active ? paper : muted, v.fonts.icons);
    v.Focus(x, y, w, h, 7);
    return click;
}

bool Toggle(const View& v, const char* id, float x, float y, bool& on) {
    const bool clicked = v.Hit(id, x - 3, y - 4, 39, 28);
    if (clicked) on = !on;
    ImGui::PushID(id);
    auto* storage = ImGui::GetStateStorage();
    const auto animation = ImGui::GetID("thumb");
    const float target = on ? 1.f : 0.f;
    const float t = std::lerp(storage->GetFloat(animation, target), target,
                              1.f - std::exp(-22.f * ImGui::GetIO().DeltaTime));
    storage->SetFloat(animation, t);
    ImGui::PopID();
    if (on) v.Shadow(x + 1, y + 2, 30, 16, 8, 5, .85f);
    v.Box(x, y, 32, 19, on ? slate : IM_COL32(218, 218, 218, 255), 10);
    v.Dot(x + std::lerp(9.5f, 22.5f, t), y + 9.5f, 7.4f, paper);
    v.Dot(x + std::lerp(9.5f, 22.5f, t), y + 9.5f, 2.2f, on ? slate : shell);
    v.Focus(x, y, 32, 19, 10);
    return clicked;
}

void Logo(const View& v, float x, float y, float size) {
    const auto p = [&](float a, float b) { return v.At(x + a * size, y + b * size); };
    const ImU32 light = IM_COL32(50, 76, 195, 255);
    const ImU32 dark = IM_COL32(39, 49, 143, 255);
    const ImVec2 upper[]{p(0, .06f), p(.68f, .06f), p(.88f, .13f), p(.97f, .24f),
        p(.97f, .32f), p(.73f, .32f), p(.63f, .26f), p(.16f, .26f)};
    const ImVec2 mid[]{p(.27f, .41f), p(.70f, .41f), p(.79f, .33f), p(.97f, .29f),
        p(.94f, .46f), p(.79f, .62f), p(.46f, .62f)};
    v.draw->AddConcavePolyFilled(upper, int(std::size(upper)), light);
    v.draw->AddConcavePolyFilled(mid, int(std::size(mid)), dark);
    v.draw->AddQuadFilled(p(.56f, .71f), p(.78f, .71f), p(1, .95f), p(.76f, .95f), light);
}

enum Sprite {
    Helmet, Chestplate, Leggings, Boots, Totem, DiamondSword, EnderPearl, GoldenApple,
    EnchantedApple, Bow, Crossbow, IronSword, ExperienceBottle, Firework, Pickaxe, WaterBucket,
    Potion, Steak, Arrow, IronIngot, Diamond, Emerald, Obsidian, EffectSpeed, EffectRegen,
    EffectInvisible, EffectFireResist, Steve, Zombie, Alex
};

void DrawSprite(const View& v, Sprite sprite, float x, float y, float size,
                float angle = 0, ImU32 tint = IM_COL32_WHITE, float rounding = 0) {
    constexpr float width = 640, height = 320;
    const float u = float(sprite % 8 * 80 + 4);
    const float t = float(sprite / 8 * 80 + 4);
    const auto texture = static_cast<ImTextureID>(v.fonts.sprites);
    const ImVec2 uv0{u / width, t / height};
    const ImVec2 uv1{(u + 72) / width, (t + 72) / height};
    if (angle == 0) {
        const ImVec2 p = v.At(x, y);
        const ImVec2 min{std::round(p.x), std::round(p.y)};
        const float side = std::max(1.f, std::round(size * v.scale));
        const ImVec2 max{min.x + side, min.y + side};
        if (rounding > 0) v.draw->AddImageRounded(texture, min, max, uv0, uv1, tint, rounding * v.scale);
        else v.draw->AddImage(texture, min, max, uv0, uv1, tint);
        return;
    }

    const float sine = std::sin(angle), cosine = std::cos(angle);
    const auto corner = [&](float a, float b) {
        return v.At(x + size * (.5f + a * cosine - b * sine),
                    y + size * (.5f + a * sine + b * cosine));
    };
    v.draw->AddImageQuad(texture, corner(-.5f, -.5f), corner(.5f, -.5f), corner(.5f, .5f),
        corner(-.5f, .5f), uv0, {uv1.x, uv0.y}, uv1, {uv0.x, uv1.y}, tint);
}

void Avatar(const View& v, float x, float y, float diameter) {
    v.Dot(x + diameter * .5f, y + diameter * .5f, diameter * .5f, paper);
    DrawSprite(v, Steve, x + 1, y + 1, diameter - 2, 0, paper, diameter * .5f);
}

void Section(const View& v, float x, float y, const char* label) {
    v.Text(x, y, label, 9, muted, v.fonts.semibold);
}

void Group(const View& v, float x, float y, float w, float h) {
    v.Shadow(x, y, w, h, 13, 5, .36f);
    v.Box(x, y, w, h, paper, 13);
}

void Segment(const View& v, const char* id, float x, float y, float w, float h,
             int& active, std::initializer_list<const char*> labels) {
    ImGui::PushID(id);
    v.Box(x, y, w, h, wash, h * .45f);
    const float cell = (w - 4) / float(labels.size());
    int i = 0;
    for (auto label : labels) {
        const float start = x + 2 + cell * i;
        if (v.Hit(label, start, y + 2, cell, h - 4)) active = i;
        if (active == i || ImGui::IsItemHovered())
            v.Box(start, y + 2, cell, h - 4, active == i ? paper : shell, (h - 4) * .4f);
        v.Center(start, y + 2, cell, h - 4, label, 9, active == i ? ink : muted, v.fonts.semibold);
        v.Focus(start, y + 2, cell, h - 4, 8);
        ++i;
    }
    ImGui::PopID();
}

void Ruler(const View& v, float x, float y, float w, const char* id, float& value, float low, float high) {
    v.Hit(id, x, y, w, 23, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_EnableNav);
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(0))
        value = std::round(std::lerp(low, high, std::clamp((ImGui::GetIO().MousePos.x - v.At(x, y).x) / (w * v.scale), 0.f, 1.f)));
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) {
        value = std::clamp(value + (float(ImGui::IsKeyPressed(ImGuiKey_RightArrow)) -
                                   float(ImGui::IsKeyPressed(ImGuiKey_LeftArrow))), low, high);
        v.Focus(x, y, w, 23, 3);
    }
    constexpr int ticks = 41;
    const float ratio = std::clamp((value - low) / (high - low), 0.f, 1.f);
    for (int i = 0; i < ticks; ++i) {
        const float index = float(i) / float(ticks - 1);
        const float cx = x + 2 + index * (w - 4);
        const float half = 4.f + 5.f * std::max(0.f, 1.f - std::abs(ratio - index) * 15.f);
        v.Line(cx, y + 11.5f - half, cx, y + 11.5f + half, index <= ratio ? slate : shell, 1.15f);
    }
}

void RulerRow(const View& v, float y, const char* icon, const char* label,
              float& value, float low, float high, float width = 213, const char* suffix = "") {
    v.Icon(14, y + 20, icon, 10);
    v.Text(34, y + 8, label, 10, ink, v.fonts.semibold);
    Ruler(v, 34, y + 24, width - 42, label, value, low, high);
    char text[18];
    std::snprintf(text, sizeof text, "%.0f%s", value, suffix);
    v.Text(width - 9 - v.Measure(text, 9), y + 8, text, 9, muted);
}

void SwitchRow(const View& v, float y, const char* icon, const char* label, const char* detail, bool& value) {
    v.Icon(14, y + 14, icon, 10);
    v.Text(34, y + 8, label, 10, ink, v.fonts.semibold);
    v.Text(34, y + 22, detail, 8, muted);
    Toggle(v, label, 173, y + 9, value);
}

void ColorRow(const View& v, float y, const char* label, Color& color) {
    v.Icon(14, y + 11, "\xef\x94\xbf", 10);
    v.Text(34, y + 10, label, 10, ink, v.fonts.semibold);
    const auto rgba = ImGui::ColorConvertFloat4ToU32({color[0], color[1], color[2], color[3]});
    char hex[12];
    std::snprintf(hex, sizeof hex, "#%02X%02X%02X", rgba & 255u, (rgba >> 8u) & 255u, (rgba >> 16u) & 255u);
    v.Text(173 - v.Measure(hex, 8), y + 11, hex, 8, muted);
    const bool open = v.Hit(label, 176, y, 38, 31);
    v.Box(183, y + 7, 26, 16, wash, 5);
    v.Box(183, y + 7, 26, 16, rgba, 5);
    v.Outline(183, y + 7, 26, 16, shell, 5);
    v.Focus(183, y + 7, 26, 16, 5);
    if (open) ImGui::OpenPopup(label);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 12 * v.scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, v.Size(12, 12));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, paper);
    if (ImGui::BeginPopup(label)) {
        ImGui::TextUnformatted(label);
        ImGui::SetNextItemWidth(175 * v.scale);
        ImGui::ColorPicker4("##Color", color.data(), ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_DisplayHex);
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

View BeginRegion(const View& window, const char* name, float x, float y, float w, float h) {
    ImGui::SetCursorScreenPos(window.At(x, y));
    ImGui::BeginChild(name, window.Size(w, h), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
    return {window.fonts, ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), window.scale};
}

void EndRegion(const View& region, float height) {
    ImGui::SetCursorScreenPos(region.At(0, height));
    ImGui::Dummy({1, 1});
    ImGui::EndChild();
}

ImU32 Alpha(ImU32 color, float opacity);

void Armor(const View& v, float x, float y, float scale = 1, int layout = 0,
           bool offhand = true, float opacity = 1, int background = 0, bool lowWarning = true) {
    constexpr Sprite pieces[]{Helmet, Chestplate, Leggings, Boots, Totem};
    constexpr const char* counts[]{"88", "84", "17", "71", "100"};
    constexpr float durability[]{.88f, .84f, .17f, .71f, 1.f};
    const ImU32 mint = Alpha(IM_COL32(140, 217, 176, 255), opacity);
    const ImU32 danger = Alpha(IM_COL32(240, 121, 112, 255), opacity);
    const int count = offhand ? 5 : 4;
    if (background == 0) v.Shadow(x, y, (11 + count * 25.f) * scale, 42 * scale, 9 * scale, 5, opacity);
    if (background != 2)
        v.Box(x, y, (11 + count * 25.f) * scale, 42 * scale, Alpha(IM_COL32(57, 58, 58, 255), opacity), 9 * scale);
    for (int i = 0; i < count; ++i) {
        const float xx = x + (6 + 25 * i) * scale;
        const bool warn = i == 2 && lowWarning;
        if (background != 2)
            v.Box(xx, y + 5 * scale, 23 * scale, 22 * scale,
                  Alpha(warn ? IM_COL32(97, 65, 66, 255) : IM_COL32(65, 69, 69, 255), opacity), 5 * scale);
        DrawSprite(v, pieces[i], xx + 3.5f * scale, y + 8 * scale, 16 * scale, 0, Alpha(paper, opacity));
        const ImU32 number = background == 2 && !warn ? Alpha(ink, opacity) : warn ? danger : mint;
        if (layout != 1)
            v.Center(xx, y + (layout == 2 ? 26 : 28) * scale, 23 * scale, 11 * scale,
                     counts[i], 8 * scale, number, v.fonts.semibold);
        if (layout != 0) {
            const float yy = y + (layout == 2 ? 38 : 33) * scale;
            v.Box(xx + 4 * scale, yy, 15 * scale, 1.5f * scale, Alpha(slate, opacity), scale);
            v.Box(xx + 4 * scale, yy, 15 * scale * durability[i], 1.5f * scale, number, scale);
        }
    }
}

void DrawInspector(const View& view, State& state, Module& module, int group) {
    const float width = 229;
    View v = BeginRegion(view, "inspector", 5, 5, width, 350);
    ImGui::PushID(module.name);
    v.Text(10, 13, module.name, 15, ink, v.fonts.display);
    if (Button(v, "Done", 176, 10, 43, 22, true, nullptr, ink))
        state.selected = -1;
    v.Clip(10, 35, 211, 21);
    v.Text(10, 36, module.detail, 8, muted);
    v.draw->PopClipRect();

    float y = 56;
    const auto heading = [&](const char* label) {
        Section(v, 10, y, label);
        y += 16;
    };
    const auto rows = [&](std::initializer_list<std::pair<const char*, const char*>> items) {
        Group(v, 8, y, 213, 42 * float(items.size()) + 5);
        size_t i = 0;
        for (const auto& [label, detail] : items) {
            SwitchRow(v, y + 3, i == 0 ? eye : i == 1 ? monitor : bell, label, detail, module.toggles[i]);
            y += 42;
            ++i;
        }
        y += 14;
    };

    if (group == 0) {
        v.Box(8, y, 213, 83, IM_COL32(218, 218, 218, 255), 10);
        if (state.selected == 1) {
            const float previewScale = std::clamp(module.scale * .0095f, .5f, 1.35f);
            const float halfWidth = module.toggles[0] ? 68.f : 55.5f;
            Armor(v, 115 - halfWidth * previewScale, y + 80 - 42 * previewScale, previewScale,
                  module.layout, module.toggles[0], module.opacity * .01f, module.background,
                  module.toggles[4] && module.value >= 17.f);
        } else {
            const char* preview = state.selected == 0 ? "Reztools   363 fps   25 ms   Rezolver"
                                : state.selected == 2 ? "0:57     1:16     5:40     1:28"
                                : state.selected == 3 ? "X 312.4   Y -827.0   Z 1271.8" : module.name;
            const float length = v.Measure(preview, 9, v.fonts.semibold) + 24;
            v.Box(115 - length / 2, y + 30, length, 23, IM_COL32(59, 59, 59, 255), 6);
            v.Center(115 - length / 2, y + 30, length, 23, preview, 9, paper, v.fonts.semibold);
        }
        y += 97;
        if (state.selected == 2) {
            heading("Layout");
            const char* labels[]{"List", "Icons", "Compact"};
            for (int i = 0; i < 3; ++i) {
                const float x = 8 + float(i % 2) * 108;
                const float top = y + float(i / 2) * 92;
                if (v.Hit(labels[i], x, top, 103, 86)) module.layout = i;
                Group(v, x, top, 103, 86);
                v.Box(x + 5, top + 5, 93, 56, IM_COL32(219, 219, 219, 255), 7);
                const float previewY = top + (i == 2 ? 27.f : 18.f);
                v.Box(x + 10, previewY, 83, i == 0 ? 33.f : 15.f, IM_COL32(61, 62, 62, 255), 4);
                v.Center(x + 10, previewY, 83, 15, "0:57    1:16    5:40", 7, paper);
                if (i == 0) v.Text(x + 15, previewY + 16, "Regeneration II", 6.5f, paper);
                v.Text(x + 8, top + 64, labels[i], 9, ink, v.fonts.semibold);
                v.Text(x + 8, top + 75, i == 0 ? "Names and timers" : i == 1 ? "Icon tiles" : "Inline", 7, muted);
                if (module.layout == i) v.Outline(x, top, 103, 86, slate, 13);
                v.Focus(x, top, 103, 86, 13);
            }
            y += 194;
            heading("Behavior");
            Group(v, 8, y, 213, 89);
            SwitchRow(v, y + 3, bolt, "Blink when ending", "Blink for the last 10 seconds", module.toggles[0]);
            SwitchRow(v, y + 45, eye, "Hide ambient", "Hide beacon effects", module.toggles[1]);
            y += 100;
        } else {
            heading("Display");
            Group(v, 8, y, 213, 130);
            v.Text(17, y + 16, state.selected == 1 ? "Durability" : "Layout", 10, ink, v.fonts.semibold);
            if (state.selected == 1)
                Segment(v, "durability", 76, y + 8, 136, 26, module.layout, {"Number", "Bar", "Both"});
            else
                Segment(v, "layout", 76, y + 8, 136, 26, module.layout, {"List", "Icons", "Compact"});
            SwitchRow(v, y + 42, flag, state.selected == 1 ? "Show offhand" : "Show label",
                      state.selected == 1 ? "Item in the off hand" : "Display the widget name", module.toggles[0]);
            SwitchRow(v, y + 84, "\xef\x80\x85", state.selected == 1 ? "Enchant glint" : "Show values",
                      state.selected == 1 ? "Show enchanted item glint" : "Display numeric values", module.toggles[1]);
            y += 140;
        }
        if (state.selected == 1) {
            heading("Warning");
            Group(v, 8, y, 213, 137);
            SwitchRow(v, y + 2, bell, "Warn when low", "Highlight low durability", module.toggles[4]);
            RulerRow(v, y + 42, flag, "Warn below", module.value, 0, 100);
            SwitchRow(v, y + 94, bell, "Play sound", "Play a sound at the threshold", module.toggles[5]);
            y += 147;
        }
    } else {
        heading("Behavior");
        rows({{"On-screen alert", "Show notifications on screen"}, {"Play sound", "Play a notification sound"}});
        Group(v, 8, y, 213, 55);
        RulerRow(v, y, gear, "Intensity", module.value, 0, 100);
        y += 65;
    }

    if (group == 0) {
        heading("Position");
        Group(v, 8, y, 213, 180);
        v.Icon(14, y + 27, monitor);
        v.Text(34, y + 20, "Anchor", 10, ink, v.fonts.semibold);
        v.Text(34, y + 34, "Screen corner or edge", 8, muted);
        for (int i = 0; i < 9; ++i) {
            ImGui::PushID(i);
            const float x = 164 + float(i % 3) * 13;
            const float yy = y + 10 + float(i / 3) * 13;
            if (v.Hit("Anchor", x, yy, 12, 12)) module.anchor = i;
            v.Box(x, yy, 11, 11, module.anchor == i ? slate : ImGui::IsItemHovered() ? slate : shell, 2);
            v.Focus(x, yy, 11, 11, 2);
            ImGui::PopID();
        }
        RulerRow(v, y + 64, monitor, "Offset X", module.offsetX, -100, 100);
        RulerRow(v, y + 117, monitor, "Offset Y", module.offsetY, -100, 100);
        y += 191;
    }

    heading("Appearance");
    Group(v, 8, y, 213, 193);
    RulerRow(v, y + 3, "\xef\x89\x87", "Scale", module.scale, 50, 200);
    RulerRow(v, y + 55, monitor, "Opacity", module.opacity, 0, 100);
    v.Text(17, y + 115, "Background", 10, ink, v.fonts.semibold);
    Segment(v, "background", 17, y + 129, 194, 28, module.background, {"Soft", "Solid", "None"});
    ColorRow(v, y + 159, "Accent Color", module.color);
    ImGui::PopID();
    EndRegion(v, y + 205);
}

float DrawModules(const View& v, State& state, int group, float width) {
    v.Text(5, 0, pageNames[state.page], 15, ink, v.fonts.display);
    float y = 26;
    if (group == 0) {
        Group(v, 3, y, width - 6, 89);
        v.Text(16, y + 11, "Info Elements", 11, ink, v.fonts.semibold);
        float x = 15, cy = y + 32;
        for (size_t i = 0; i < std::size(chips); ++i) {
            const float w = v.Measure(chips[i], 9.5f, v.fonts.semibold) + 17;
            if (x + w > width - 20) { x = 15; cy += 25; }
            if (Button(v, chips[i], x, cy, w, 20, state.info[i])) state.info[i] = !state.info[i];
            x += w + 5;
        }
        y += 99;
    }
    if (state.page == Marks) {
        Group(v, 3, y, width - 6, 50);
        ImGui::SetCursorScreenPos(v.At(13, y + 14));
        ImGui::SetNextItemWidth(167 * v.scale);
        ImGui::InputTextWithHint("##mark", "Waypoint", state.markName, sizeof state.markName);
        if (Button(v, "Add mark", width - 103, y + 12, 89, 25, false, plus) && state.markName[0])
            state.marks.emplace_back(state.markName);
        y += 60;
        for (size_t i = 0; i < state.marks.size(); ++i) {
            ImGui::PushID(int(i));
            Group(v, 3, y, width - 6, 38);
            v.Icon(14, y + 13, pin);
            v.Text(33, y + 12, state.marks[i].c_str(), 11, ink, v.fonts.semibold);
            const bool remove = IconButton(v, "Delete mark", cross, width - 40, y + 8, 23, 22);
            ImGui::PopID();
            y += 46;
            if (remove) { state.marks.erase(state.marks.begin() + i); break; }
        }
    }
    auto& modules = state.modules[group];
    for (int i = 0; i < int(modules.size()); ++i) {
        Module& module = modules[i];
        ImGui::PushID(i);
        Group(v, 3, y, width - 6, 44);
        const float toggleX = width - 47;
        const float configX = toggleX - 29;
        v.Clip(14, y + 2, configX - 20, 37);
        v.Text(14, y + 8, module.name, 11, ink, v.fonts.display);
        v.Text(14, y + 24, module.detail, 9.f, muted);
        v.draw->PopClipRect();
        if (IconButton(v, "Settings", gear, configX, y + 11, 22, 22, state.selected == i))
            state.selected = state.selected == i ? -1 : i;
        if (Toggle(v, module.name, toggleX, y + 12.5f, module.on))
            Notify(state, module.name, module.on ? "Module enabled" : "Module disabled", module.on);
        ImGui::PopID();
        y += 54;
    }
    return y;
}

void Pattern(const View& v, float x, float y, float w, float h, ImU32 base, unsigned seed) {
    v.Box(x, y, w, h, base, 13);
    for (int row = 0; row < int((h - 6) / 10); ++row) {
        for (int col = 0; col < int((w - 10) / 10); ++col) {
            const unsigned hash = (unsigned(row * 61 + col * 137) + seed) * 12582917u;
            const int alpha = ((hash ^ (hash >> 16)) % 17);
            v.Box(x + 6 + float(col) * 10, y + 5 + float(row) * 10, 8, 8,
                  IM_COL32(244, 250, 255, alpha), 1.5f);
        }
    }
}

float DrawHome(const View& v, State& state, float width) {
    v.Text(5, 0, "Home", 15, ink, v.fonts.display);
    const float w = width - 6;
    const bool zombie = state.banner % 2 != 0;
    const float x = 3, y = 26;
    Pattern(v, x, y, w, 145, zombie ? IM_COL32(28, 112, 94, 255) : IM_COL32(44, 86, 224, 255), 13);
    v.Clip(x + 6, y + 3, w - 12, 142);
    DrawSprite(v, zombie ? Zombie : Steve, x + w - 129, y + 59, 111, -.19f);
    v.draw->PopClipRect();
    v.Text(x + 14, y + 13, zombie ? "COMMUNITY" : "WELCOME", 17, paper, v.fonts.display);
    v.Text(x + 14, y + 33, zombie ? "PLUGINS" : "TO REZTOOLS V2", 17, paper, v.fonts.display);
    v.Text(x + 14, y + 59, zombie ? "Browse server plugins and community" : "Radar, inventory, and cloud plugins.", 8.4f, IM_COL32(221, 231, 252, 255), v.fonts.semibold);
    v.Text(x + 14, y + 70, zombie ? "add-ons with one-click installation." : "Everything new is ready in the menu.", 8.4f, IM_COL32(221, 231, 252, 255), v.fonts.semibold);
    if (Button(v, zombie ? "Plugins" : "mc.funtime.su", x + 14, y + 102, 106, 27, true,
               zombie ? grid : globe, IM_COL32(20, 32, 58, 255))) {
        if (zombie) state.page = Plugins;
        else {
            ImGui::SetClipboardText("mc.funtime.su");
            Notify(state, "Server address", "Copied to clipboard");
        }
    }
    for (int i = 0; i < 2; ++i) {
        ImGui::PushID(i);
        const float ix = x + w - 32 + 9.f * i;
        if (v.Hit("Banner", ix - 3, y + 132, 9, 10)) state.banner = i;
        v.Dot(ix, y + 137, state.banner == i ? 2.5f : 1.8f,
              state.banner == i ? paper : IM_COL32(224, 232, 255, 125));
        ImGui::PopID();
    }

    const float top = y + 154;
    Group(v, x, top, w, 115);
    Avatar(v, x + 10, top + 11, 30);
    v.Text(x + 49, top + 13, "Rezolver", 11, ink, v.fonts.display);
    v.Box(x + 105, top + 12, 36, 14, wash, 6);
    v.Center(x + 105, top + 12, 36, 14, "+ PRO", 7.5f, muted, v.fonts.semibold);
    v.Text(x + 49, top + 28, "Subscription active until November 28, 2026.", 8, muted);
    if (Button(v, "Renew", x + w - 71, top + 13, 62, 22, true))
        ImGui::OpenPopup("Subscription");
    if (ImGui::BeginPopup("Subscription")) {
        ImGui::TextUnformatted("Rezolver  •  PRO");
        ImGui::TextUnformatted("34 days remaining");
        ImGui::EndPopup();
    }
    v.Text(x + 10, top + 50, "34 days left", 9, ink, v.fonts.semibold);
    v.Text(x + w - 33, top + 51, "of 60", 8, muted);
    v.Box(x + 10, top + 63, w - 20, 3.5f, wash, 2);
    v.Box(x + 10, top + 63, (w - 20) * .567f, 3.5f, slate, 2);

    const char* labels[]{"Devices", "Build", "HWID"};
    const char* stats[]{"1 of 2", "v2.0.4 · stable", "Linked"};
    const char* statIcons[]{monitor, "\xef\x89\x87", lock};
    const float tile = (w - 30) / 3.f;
    for (int i = 0; i < 3; ++i) {
        const float xx = x + 10 + (tile + 5) * i;
        v.Box(xx, top + 74, tile, 32, IM_COL32(247, 247, 247, 255), 6);
        v.Icon(xx + 9, top + 85, statIcons[i], 9);
        v.Text(xx + 25, top + 80, labels[i], 7.5f, muted);
        v.Text(xx + 25, top + 91, stats[i], 8.5f, ink, v.fonts.semibold);
    }
    int enabled = 0, widgets = 0;
    for (size_t i = 0; i < state.modules.size(); ++i) {
        for (const auto& module : state.modules[i]) {
            if (i == 0) widgets += module.on;
            else enabled += module.on;
        }
    }
    const char* shortcuts[]{"Modules on", "HUD widgets", "Plugins"};
    const char* shortcutIcons[]{bolt, monitor, grid};
    const int counters[]{enabled, widgets, int(state.installed.size() + state.published.size())};
    const Page destinations[]{Visuals, Hud, Plugins};
    const float box = (w - 14) / 3;
    for (int i = 0; i < 3; ++i) {
        const float xx = x + (box + 7) * i;
        const float yy = top + 124;
        if (v.Hit(shortcuts[i], xx, yy, box, 42)) state.page = destinations[i];
        Group(v, xx, yy, box, 42);
        v.Icon(xx + 10, yy + 14, shortcutIcons[i], 11, slate);
        char count[14];
        std::snprintf(count, sizeof count, "%d", counters[i]);
        v.Text(xx + 28, yy + 7, count, 14, ink, v.fonts.display);
        v.Text(xx + 28, yy + 24, shortcuts[i], 8.4f, muted);
        v.Focus(xx, yy, box, 42, 12);
    }
    return top + 172;
}

void ApplyDemo(State& state, int preset) {
    for (int group = 0; group < int(state.modules.size()); ++group) {
        for (int i = 0; i < int(state.modules[group].size()); ++i)
            state.modules[group][i].on = group == 0 ? ((i + preset) % 4 != 3)
                : ((i + group + preset) % (3 + preset) == 0);
    }
    for (int i = 0; i < int(state.info.size()); ++i) state.info[i] = (i + preset) % 3 == 0;
}

float DrawConfigs(const View& v, State& state, float width) {
    v.Text(5, 0, "Configs", 15, ink, v.fonts.display);
    Segment(v, "source", 4, 25, 155, 25, state.configTab, {"Presets", "My configs"});
    float y = 58;
    if (state.configTab == 0) {
        const char* names[]{"PvP", "Bedwars", "Survival"};
        const char* details[]{"Combat HUD for targets, armor,\nand active effects.",
                              "Keep track of inventory, chests,\nand beds at a glance.",
                              "Navigate with coordinates, compass,\nwaypoints, and radar."};
        constexpr ImU32 colors[]{IM_COL32(57, 98, 231, 255), IM_COL32(215, 56, 78, 255), IM_COL32(40, 153, 119, 255)};
        for (int i = 0; i < 3; ++i) {
            const bool click = v.Hit(names[i], 3, y, width - 6, 89);
            Group(v, 3, y, width - 6, 89);
            Pattern(v, 10, y + 7, 115, 75, colors[i], i * 42u);
            v.Box(16, y + 12, 43, 6, paper, 3);
            v.Box(53, y + 40, 30, 9, paper, 2);
            v.Box(99, y + 12, 20, 17, paper, 2);
            v.Box(99, y + 33, 20, 17, paper, 2);
            v.Box(99, y + 58, 20, 13, paper, 2);
            v.Box(55, y + 66, 27, 7, paper, 2);
            v.Text(137, y + 15, names[i], 12, ink, v.fonts.display);
            v.Text(137, y + 32, details[i], 8.5f, muted);
            v.Box(137, y + 60, 51, 15, wash, 6);
            v.Center(137, y + 60, 51, 15, "12 modules", 7.5f, muted);
            v.Box(193, y + 60, 51, 15, wash, 6);
            v.Center(193, y + 60, 51, 15, "5 widgets", 7.5f, muted);
            v.Dot(257, y + 67, 4, colors[i]);
            v.Focus(3, y, width - 6, 89, 13);
            if (click) {
                ApplyDemo(state, i);
                Notify(state, names[i], "Preset applied");
            }
            y += 96;
        }
    } else {
        Group(v, 3, y, width - 6, 55);
        ImGui::SetCursorScreenPos(v.At(15, y + 17));
        ImGui::SetNextItemWidth(170 * v.scale);
        ImGui::InputTextWithHint("##name", "Config name", state.configName, sizeof state.configName);
        if (Button(v, "Save config", width - 112, y + 14, 96, 26, false, plus) && state.configName[0]) {
            const auto found = std::find_if(state.presets.begin(), state.presets.end(),
                [&](const Preset& p) { return p.name == state.configName; });
            const Preset snapshot{state.configName, state.modules, state.info};
            if (found == state.presets.end()) state.presets.push_back(snapshot);
            else *found = snapshot;
            Notify(state, state.configName, "Config saved for this session");
        }
        y += 65;
        if (state.presets.empty()) v.Text(16, y + 7, "No saved configs", 10, muted);
        for (size_t i = 0; i < state.presets.size(); ++i) {
            ImGui::PushID(int(i));
            Group(v, 3, y, width - 6, 48);
            v.Text(16, y + 16, state.presets[i].name.c_str(), 12, ink, v.fonts.semibold);
            if (Button(v, "Apply", width - 131, y + 12, 69, 24, true)) {
                state.modules = state.presets[i].modules;
                state.info = state.presets[i].info;
                Notify(state, state.presets[i].name.c_str(), "Config applied");
            }
            const bool remove = IconButton(v, "Delete config", cross, width - 49, y + 12, 29, 24);
            ImGui::PopID();
            y += 57;
            if (remove) { state.presets.erase(state.presets.begin() + i); break; }
        }
    }
    return y;
}

float DrawPlugins(const View& v, State& state, float width) {
    v.Text(5, 0, "Plugins", 15, ink, v.fonts.display);
    Group(v, 3, 26, width - 6, 50);
    v.Box(12, 34, 32, 32, slate, 9);
    v.Center(12, 34, 32, 32, cloud, 14, paper, v.fonts.icons);
    v.Text(54, 36, "Cloud plugins", 11, ink, v.fonts.display);
    v.Text(54, 52, "24 community plugins", 8, muted);
    if (Button(v, "Publish plugin", width - 108, 38, 93, 23, false, cloud))
        ImGui::OpenPopup("Publish plugin");
    if (ImGui::BeginPopup("Publish plugin")) {
        ImGui::TextUnformatted("New local plugin card");
        ImGui::InputTextWithHint("##title", "Plugin name", state.pluginName, sizeof state.pluginName);
        if (ImGui::Button("Add plugin") && state.pluginName[0]) {
            state.published.emplace_back(state.pluginName);
            state.pluginName[0] = '\0';
            state.pluginTab = 1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    Segment(v, "plugin source", 4, 84, 148, 25, state.pluginTab, {"Discover", "Installed"});
    const char* tags[]{"All", "Servers", "Combat", "Visuals", "HUD", "Utility", "Fun"};
    float pos = 4;
    for (int i = 0; i < int(std::size(tags)); ++i) {
        const float w = 16 + v.Measure(tags[i], 9.5f, v.fonts.semibold);
        if (Button(v, tags[i], pos, 119, w, 20, state.category == i)) state.category = i;
        pos += w + 4;
    }
    const char* names[]{"FunTime", "ReallyWorld", "HUD Studio", "Visual Effects"};
    const char* titles[]{"FunTime Helper", "ReallyWorld Assistant", "HUD Studio", "Visual Effects"};
    const char* descriptions[]{"Quick server actions", "Server companion",
                               "Widget layout and sizing", "Colors, themes, and highlights"};
    const ImU32 colors[]{IM_COL32(217, 66, 52, 255), IM_COL32(220, 136, 44, 255),
                         IM_COL32(66, 95, 210, 255), IM_COL32(118, 63, 152, 255)};
    const int categories[]{1, 1, 4, 3};
    const float tile = (width - 13) / 2;
    int shown = 0;
    const int entries = 4 + int(state.published.size());
    for (int i = 0; i < entries; ++i) {
        const bool custom = i >= 4;
        if ((!custom && state.pluginTab && !state.installed[i]) ||
            (state.category && state.category != (custom ? 5 : categories[i]))) continue;
        ImGui::PushID(i);
        const float x = 3 + float(shown % 2) * (tile + 7);
        const float y = 148 + float(shown / 2) * 163;
        const char* name = custom ? state.published[i - 4].c_str() : names[i];
        Group(v, x, y, tile, 155);
        Pattern(v, x + 4, y + 4, tile - 8, 78, custom ? slate : colors[i], i * 71u);
        v.Clip(x + 7, y + 5, tile - 14, 75);
        v.Text(x + 13, y + 13, "31.2k     4.8", 8, paper, v.fonts.semibold);
        v.Text(x + 13, y + 52, name, 13, paper, v.fonts.display);
        constexpr Sprite art[]{Totem, DiamondSword, Diamond, Potion};
        if (!custom) DrawSprite(v, art[i], x + tile - 54, y + 35, 43, -.20f);
        v.draw->PopClipRect();
        v.Text(x + 10, y + 91, custom ? name : titles[i], 10, ink, v.fonts.display);
        v.Text(x + 10, y + 108, custom ? "Local plugin" : descriptions[i], 8, muted);
        if (!custom) {
            v.Text(x + 10, y + 135, "v2.4    Plugin", 8, muted);
            if (Button(v, state.installed[i] ? "Installed" : "Install", x + tile - 69, y + 126, 59, 21,
                       !state.installed[i])) {
                state.installed[i] = !state.installed[i];
                Notify(state, name, state.installed[i] ? "Added to local catalog" : "Removed from local catalog",
                       state.installed[i]);
            }
        }
        ++shown;
        ImGui::PopID();
    }
    if (!shown) v.Text(14, 159, "No plugins in this category", 10, muted);
    return 160 + float((shown + 1) / 2) * 163;
}

float DrawOther(const View& v, State& state, float width) {
    v.Text(5, 0, pageNames[state.page], 15, ink, v.fonts.display);
    Group(v, 3, 26, width - 6, 57);
    if (state.page == Settings) {
        v.Text(15, 37, "Reduce motion", 11, ink, v.fonts.semibold);
        v.Text(15, 55, "Open and close panels without animation", 9, muted);
        Toggle(v, "Reduce motion", width - 49, 44, state.reduceMotion);
    } else {
        v.Icon(15, 44, "\xef\x82\x86", 17, slate);
        v.Text(43, 37, "Rezdesig", 12, ink, v.fonts.display);
        v.Text(43, 55, "@rezolverPW", 9, muted);
        if (Button(v, "Copy handle", width - 112, 42, 94, 25)) {
            ImGui::SetClipboardText("@rezolverPW");
            Notify(state, "Rezdesig", "Handle copied to clipboard");
        }
    }
    return 92;
}

ImU32 Alpha(ImU32 color, float opacity) {
    return (color & 0x00ffffffu) | (ImU32(std::clamp(opacity, 0.f, 1.f) * float(color >> 24)) << 24);
}

void HudBox(const View& v, float x, float y, float w, float h, float opacity = 1, int background = 0) {
    if (background != 2) {
        if (background == 0) v.Shadow(x, y, w, h, 7, 6, .9f * opacity);
        v.Box(x, y, w, h, Alpha(IM_COL32(57, 58, 58, 255), opacity), 7);
    }
}

void DrawWidgets(const View& v, State& s, float w, float h) {
    auto& modules = s.modules[0];
    const float margin = 18;
    const char* sample[]{"365", "25 ms", "20.0", "6", "312  -827  1271", "NE · 47°",
                         "Plains", "12:00", "11.8 b/s", "84%", "4 active", "WASD"};
    float py = h * .46f;
    constexpr int chipOrder[]{3, 0, 2, 1, 10, 4, 11, 5, 6, 7, 8, 9};
    for (std::size_t index = 0; index < std::size(chipOrder); ++index) {
        const int i = chipOrder[index];
        if (!s.info[i] && !(s.showcase && index < 6)) continue;
        const float len = v.Measure(chips[i], 9.3f) + 13;
        const float width = len + v.Measure(sample[i], 9.5f, v.fonts.semibold) + 9;
        HudBox(v, margin, py, width, 18);
        v.Text(margin + 7, py + 4, chips[i], 9.3f, IM_COL32(214, 214, 214, 255));
        v.Text(margin + len, py + 3.5f, sample[i], 9.5f, paper, v.fonts.semibold);
        py += 23;
    }

    constexpr ImVec2 dimensions[]{{283, 22}, {136, 42}, {137, 67}, {140, 32}, {73, 65}, {58, 26},
        {128, 42}, {152, 21}, {92, 92}, {122, 81}, {135, 70}, {143, 43}, {182, 66}, {131, 49}};
    const ImVec2 positions[]{
        {margin, 28}, {w / 2 - 68, h - 60}, {w - 155, 28}, {margin, h - 114},
        {w - 91, h - 83}, {w - 76, h * .49f}, {w * .27f, 57}, {w / 2 - 76, 29},
        {w - 110, 110}, {margin, h * .46f - 89}, {w - 153, h * .54f},
        {margin, h - 163}, {w - 200, h - 155}, {margin, 56}};
    for (int i = 0; i < int(modules.size()); ++i) {
        const auto& m = modules[i];
        if (!m.on && !s.showcase) continue;
        const float opacity = m.opacity * .01f;
        const float scale = m.scale * .01f;
        const ImVec2 dim = dimensions[i];
        ImVec2 p = positions[i];
        if (m.anchor != 7) {
            const int row = m.anchor / 3, col = m.anchor % 3;
            p.x = col == 0 ? margin : col == 1 ? (w - dim.x * scale) * .5f : w - dim.x * scale - margin;
            p.y = row == 0 ? 57 : row == 1 ? (h - dim.y * scale) * .5f : h - dim.y * scale - margin;
        }
        p.x = std::clamp(p.x + s.hudDrag[i].x + m.offsetX, 4.f, std::max(4.f, w - 4 - dim.x * scale));
        p.y = std::clamp(p.y + s.hudDrag[i].y + m.offsetY, 4.f, std::max(4.f, h - 4 - dim.y * scale));
        View hv{v.fonts, v.draw, v.At(p.x, p.y), v.scale * scale};
        if (!s.lockHud) {
            ImGui::PushID(i);
            v.Hit("Drag HUD widget", p.x, p.y, dim.x * scale, dim.y * scale, ImGuiButtonFlags_MouseButtonLeft);
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
                s.hudDrag[i].x += ImGui::GetIO().MouseDelta.x / v.scale;
                s.hudDrag[i].y += ImGui::GetIO().MouseDelta.y / v.scale;
            }
            ImGui::PopID();
        }
        const ImU32 fg = Alpha(m.background == 2 ? ink : paper, opacity);
        const ImU32 dimText = Alpha(m.background == 2 ? muted : IM_COL32(204, 206, 209, 255), opacity);
        if (i != 1) HudBox(hv, 0, 0, dim.x, dim.y, opacity, m.background);
        switch (i) {
        case 0:
            Logo(hv, 8, 5, 12);
            hv.Text(26, 5, "Reztools", 9, fg, hv.fonts.display);
            hv.Text(76, 5, "365 fps", 9, fg, hv.fonts.semibold);
            hv.Text(122, 5, "25 ms", 9, fg, hv.fonts.semibold);
            hv.Text(161, 5, "Rezolver", 9, fg, hv.fonts.semibold);
            hv.Text(213, 5, "mc.example.net", 8, dimText);
            break;
        case 1:
            Armor(hv, 0, 0, 1.f, m.layout, m.toggles[0], opacity, m.background,
                  m.toggles[4] && m.value >= 17.f);
            break;
        case 2: {
            const char* names[]{"Speed II", "Regeneration II", "Invisibility", "Fire Resistance"};
            const char* times[]{"0:57", "1:16", "5:40", "1:28"};
            constexpr Sprite effects[]{EffectSpeed, EffectRegen, EffectInvisible, EffectFireResist};
            if (m.layout == 0) {
                hv.Text(8, 6, "Effects", 9, fg, hv.fonts.semibold);
                for (int row = 0; row < 4; ++row) {
                    DrawSprite(hv, effects[row], 5, 18 + row * 11.f, 10, 0, Alpha(paper, opacity));
                    hv.Text(18, 19 + row * 11.f, names[row], 7.5f, dimText);
                    hv.Text(108, 19 + row * 11.f, times[row], 7.5f, fg);
                }
            } else {
                for (int col = 0; col < 4; ++col) {
                    DrawSprite(hv, effects[col], 8 + col * 33.f, 14, 18, 0, Alpha(paper, opacity));
                    hv.Center(col * 33.f, 34, 34, 16, times[col], 8.5f, fg, hv.fonts.semibold);
                }
            }
            break;
        }
        case 3:
            hv.Text(8, 6, "X 312.4   Y -827.0   Z 1271.8", 8.6f, fg, hv.fonts.semibold);
            hv.Text(8, 19, "NE · 47°     Plains", 7.6f, dimText);
            break;
        case 4: {
            const char* keys[]{"W", "A", "S", "D", "LMB", "RMB"};
            const ImGuiKey keyIds[]{ImGuiKey_W, ImGuiKey_A, ImGuiKey_S, ImGuiKey_D, ImGuiKey_None, ImGuiKey_None};
            for (int k = 0; k < 6; ++k) {
                const float x = k == 0 ? 27.f : k < 4 ? 5.f + (k - 1.f) * 22.f : 5.f + (k - 4.f) * 32.f;
                const float yy = k == 0 ? 4.f : k < 4 ? 24.f : 44.f;
                const float width = k < 4 ? 19.f : 29.f;
                const bool held = k < 4 ? ImGui::IsKeyDown(keyIds[k]) : ImGui::IsMouseDown(k - 4);
                hv.Box(x, yy, width, 17, Alpha(held ? blue : IM_COL32(78, 79, 79, 255), opacity), 4);
                hv.Center(x, yy, width, 17, keys[k], 8, fg, hv.fonts.semibold);
            }
            break;
        }
        case 5:
            hv.Center(0, 0, dim.x, dim.y, "11.8 b/s", 12, fg, hv.fonts.display);
            break;
        case 6:
            DrawSprite(hv, Steve, 6, 9, 23, 0, Alpha(paper, opacity), 4);
            hv.Text(36, 7, "annihilatorr", 8, fg, hv.fonts.display);
            hv.Box(36, 24, 83, 3, IM_COL32(92, 65, 67, 255), 1.5f);
            hv.Box(36, 24, 60, 3, IM_COL32(234, 89, 105, 255), 1.5f);
            hv.Text(36, 31, "16.5 HP    4.8 m", 7, dimText);
            break;
        case 7:
            hv.Center(0, 0, dim.x, dim.y, "W      NW      N      NE      E", 8.5f, fg, hv.fonts.semibold);
            hv.Dot(73, 4, 1.5f, IM_COL32(227, 99, 118, 255));
            break;
        case 8:
            for (int line = 1; line < 5; ++line) {
                hv.Line(line * 18.f, 10, line * 18.f, 84, Alpha(IM_COL32(91, 91, 91, 255), opacity), .5f);
                hv.Line(10, 10 + line * 15.f, 82, 10 + line * 15.f, Alpha(IM_COL32(91, 91, 91, 255), opacity), .5f);
            }
            hv.Icon(42, 41, "\xef\x84\xa4", 11, fg);
            DrawSprite(hv, Zombie, 17, 23, 13, 0, Alpha(paper, opacity), 2);
            DrawSprite(hv, Alex, 62, 65, 13, 0, Alpha(paper, opacity), 2);
            DrawSprite(hv, Steve, 21, 67, 13, 0, Alpha(paper, opacity), 2);
            break;
        case 9:
            hv.Text(7, 8, "Hotkeys", 9.5f, fg, hv.fonts.semibold);
            hv.Text(7, 24, "No shortcuts", 8, dimText);
            break;
        case 10: {
            hv.Text(7, 7, "Staff List", 9, fg, hv.fonts.semibold);
            const char* names[]{"annihilatorr", "Andronic", "Rezolver"};
            const char* roles[]{"ADMIN", "OWNER", "HELPER"};
            for (int row = 0; row < 3; ++row) {
                constexpr Sprite portraits[]{Steve, Alex, Zombie};
                DrawSprite(hv, portraits[row], 7, 23 + row * 14.f, 8, 0, Alpha(paper, opacity));
                hv.Text(21, 22 + row * 14.f, names[row], 8, dimText);
                hv.Text(98, 23 + row * 14.f, roles[row], 6.8f, Alpha(IM_COL32(237, 150, 107, 255), opacity));
            }
            break;
        }
        case 11:
            hv.Box(5, 5, 32, 32, Alpha(blue, opacity), 6);
            hv.Center(5, 5, 32, 32, music, 11, fg, hv.fonts.icons);
            hv.Text(44, 7, "Ocean Flat", 9, fg, hv.fonts.display);
            hv.Text(44, 20, "King Tubby", 8, dimText);
            hv.Box(44, 34, 90, 2, Alpha(slate, opacity), 1);
            hv.Box(44, 34, 49, 2, Alpha(blue, opacity), 1);
            break;
        case 12: {
            hv.Text(8, 7, "Inventory", 9, fg, hv.fonts.semibold);
            constexpr Sprite inventory[]{DiamondSword, EnderPearl, GoldenApple, EnchantedApple, Bow,
                Crossbow, IronSword, ExperienceBottle, Firework, Pickaxe, WaterBucket, Potion, Steak,
                Arrow, IronIngot, Diamond, Emerald, Obsidian};
            for (int slot = 0; slot < int(std::size(inventory)); ++slot) {
                const float x = 7 + (slot % 9) * 19.f;
                const float y = 22 + (slot / 9) * 18.f;
                hv.Box(x, y, 16, 15, Alpha(IM_COL32(75, 77, 77, 255), opacity), 2);
                DrawSprite(hv, inventory[slot], x + 1, y, 14, 0, Alpha(paper, opacity));
            }
            break;
        }
        case 13:
            hv.Text(8, 7, "Session", 9, fg, hv.fonts.semibold);
            hv.Text(8, 21, "Playtime       Kills      Deaths     K/D", 7, dimText);
            hv.Text(8, 33, "0:48:01     14      3      4.67", 9, fg, hv.fonts.display);
            break;
        }
    }
}

void Toolbar(const View& v, State& s, float width) {
    constexpr float w = 266;
    const float x = (width - w) * .5f;
    v.Shadow(x, 6, w, 24, 13, 9, .7f);
    v.Box(x, 6, w, 24, paper, 13);
    if (Button(v, s.visible ? "Hide menu" : "Show menu", x + 4, 7, 68, 22, false, eye, slate, paper)) s.visible = !s.visible;
    if (Button(v, "Center", x + 74, 7, 54, 22, false, "\xef\x81\x9b", slate, paper)) s.move = {};
    if (Button(v, "Showcase", x + 130, 7, 65, 22, s.showcase, "\xef\x80\xbd", slate, paper)) s.showcase = !s.showcase;
    if (Button(v, "Reset HUD", x + 196, 7, 66, 22, false, grid, slate, paper)) {
        s.modules[0] = DefaultModules()[0];
        s.hudDrag = {};
        s.info = {};
        s.showcase = false;
        Notify(s, "HUD", "Layout reset");
    }
}

void Sidebar(const View& v, State& state, float left, float height) {
    const bool expanded = left > 100;
    Logo(v, 12, 12, 25);
    if (expanded) {
        v.Text(48, 12, "Reztools", 14, ink, v.fonts.display);
        v.Text(48, 30, "v2", 9, muted, v.fonts.semibold);
    }
    for (std::size_t i = 0; i < std::size(sidebarOrder); ++i) {
        const Page page = sidebarOrder[i];
        const float y = 48 + static_cast<float>(i) * (expanded ? 24.f : 22.f) + (page == Community && expanded ? 25.f : 0.f);
        if (page == Community && expanded) v.Text(16, y - 22, "More", 8.5f, muted);
        const bool clicked = v.Hit(pageNames[page], 9, y, left - 18, 22);
        if (clicked) {
            state.page = page;
            state.selected = -1;
        }
        if (state.page == page || ImGui::IsItemHovered())
            v.Box(9, y, left - 18, 22, state.page == page ? paper : wash, 7);
        v.Center(10, y, 29, 22, pageIcons[page], 10, muted, v.fonts.icons);
        if (expanded) v.Text(40, y + 5, pageNames[page], 10, ink, v.fonts.semibold);
        v.Focus(9, y, left - 18, 22, 7);
    }
    if (expanded) {
        Avatar(v, 10, height - 34, 24);
        v.Text(40, height - 27, "Rezolver", 9.5f, ink, v.fonts.semibold);
        if (IconButton(v, "Preferences", gear, left - 48, height - 33, 21, 22, false, true))
            state.page = Settings, state.selected = -1;
        if (IconButton(v, "Account", squarePlus, left - 25, height - 33, 18, 22, false, true))
            state.page = Home, state.selected = -1;
    } else {
        Avatar(v, 13, height - 76, 23);
        if (IconButton(v, "Preferences", gear, 14, height - 49, 21, 22, false, true))
            state.page = Settings, state.selected = -1;
        if (IconButton(v, "Account", squarePlus, 14, height - 25, 21, 22, false, true))
            state.page = Home, state.selected = -1;
    }
}

void DrawMenu(const View& v, State& state, float width, float height) {
    constexpr float tall = 370;
    const float left = state.leftWidth;
    const float body = 558 - left;
    const float right = state.rightWidth;
    const float w = left + body + right + 4;
    const float x = std::clamp((width - w) * .5f + state.move.x, 4.f, std::max(4.f, width - w - 4));
    const float y = std::clamp((height - tall) * .5f + state.move.y, 36.f, std::max(36.f, height - tall - 4));
    const View menu{v.fonts, v.draw, v.At(x, y), v.scale};
    menu.Shadow(0, 0, w, tall, 19, 37);
    menu.Box(0, 0, w, tall, shell, 19);
    menu.Outline(.5f, .5f, w - 1, tall - 1, IM_COL32(247, 247, 247, 165), 19);
    menu.Box(left, 5, body - 4, tall - 10, panel, 15);
    if (right > 1)
        menu.Box(left + body + 2, 5, right - 1, tall - 10, panel, 15);

    menu.Hit("Move menu", left + 35, 3, body - 46, 36, ImGuiButtonFlags_MouseButtonLeft);
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
        state.move.x = x - (width - w) * .5f + ImGui::GetIO().MouseDelta.x / v.scale;
        state.move.y = y - (height - tall) * .5f + ImGui::GetIO().MouseDelta.y / v.scale;
    }

    Sidebar(menu, state, left, tall);
    const bool collapse = menu.Hit("Collapse sidebar", left - 9, 33, 19, 19);
    menu.Shadow(left - 9, 33, 19, 19, 10, 5, .65f);
    menu.Dot(left + .5f, 42.5f, 9.5f, paper);
    menu.Center(left - 9, 33, 19, 19, state.collapsed ? "\xef\x81\x94" : "\xef\x81\x93", 8, muted, v.fonts.icons);
    menu.Focus(left - 9, 33, 19, 19, 10);
    if (collapse) state.collapsed = !state.collapsed;

    const int group = state.page >= Hud && state.page <= Miscellaneous ? state.page - Hud : -1;
    ImGui::PushID(state.page);
    const float bodyWidth = body - 26;
    const View content = BeginRegion(menu, "page", left + 10, 22, bodyWidth, tall - 32);
    float endY = 0;
    if (group >= 0) endY = DrawModules(content, state, group, bodyWidth);
    else if (state.page == Home) endY = DrawHome(content, state, bodyWidth);
    else if (state.page == Configs) endY = DrawConfigs(content, state, bodyWidth);
    else if (state.page == Plugins) endY = DrawPlugins(content, state, bodyWidth);
    else endY = DrawOther(content, state, bodyWidth);
    EndRegion(content, endY);
    if (group >= 0 && state.selected >= 0 &&
        state.selected < int(state.modules[group].size()) && right > 228) {
        const View inspector{menu.fonts, menu.draw, menu.At(left + body + 2, 5), menu.scale};
        ImGui::PushID(state.selected);
        auto& module = state.modules[group][state.selected];
        DrawInspector(inspector, state, module, group);
        ImGui::PopID();
    }
    ImGui::PopID();

    if (right < 4) {
        const float lockX = std::min(w + 30, width - x - 28);
        const float lockY = tall * .60f;
        if (menu.Hit("Lock HUD positions", lockX - 4, lockY - 3, 29, 32)) state.lockHud = !state.lockHud;
        menu.Shadow(lockX, lockY, 20, 20, 7, 5, .85f);
        menu.Box(lockX, lockY, 20, 20, state.lockHud ? slate : ink, 7);
        menu.Center(lockX, lockY, 20, 20, state.lockHud ? lock : "\xef\x82\x9c", 9, paper, menu.fonts.icons);
        menu.Center(lockX - 7, lockY + 22, 34, 10, "HUD", 7, muted, menu.fonts.semibold);
        menu.Focus(lockX, lockY, 20, 20, 7);
    }
}

}

void Draw(const Fonts& fonts) {
    static State state;
    auto& io = ImGui::GetIO();
    const ImVec2 pixels = io.DisplaySize;
    if (pixels.x < 1 || pixels.y < 1) return;
    const float scale = std::max(.3f, std::min(pixels.x / 1152.f, pixels.y / 720.f));
    const float width = pixels.x / scale;
    const float height = pixels.y / scale;
    if (ImGui::IsKeyPressed(ImGuiKey_Insert, false)) state.visible = !state.visible;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && state.selected >= 0 && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
        state.selected = -1;
    const float dt = state.reduceMotion ? 1.f : 1.f - std::exp(-28.f * io.DeltaTime);
    state.leftWidth = std::lerp(state.leftWidth, state.collapsed ? 52.f : 158.f, dt);
    state.rightWidth = std::lerp(state.rightWidth, state.selected >= 0 ? 236.f : 0.f, dt);

    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(pixels);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6 * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {6 * scale, 4 * scale});
    ImGui::PushStyleColor(ImGuiCol_FrameBg, wash);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, shell);
    ImGui::PushStyleColor(ImGuiCol_CheckMark, blue);
    const float fontScale = ImGui::GetFont()->Scale;
    ImGui::GetFont()->Scale = 11.f / ImGui::GetFont()->FontSize * scale;
    ImGui::Begin("RezTools canvas", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    const View v{fonts, ImGui::GetWindowDrawList(), {0, 0}, scale};
    for (float y = 14; y < height; y += 17)
        for (float x = 14; x < width; x += 17)
            v.Dot(x, y, .65f, IM_COL32(90, 90, 90, 24));
    DrawWidgets(v, state, width, height);
    if (state.visible) DrawMenu(v, state, width, height);
    Toolbar(v, state, width);

    const float remaining = float(state.toastUntil - ImGui::GetTime());
    if (remaining > 0) {
        const float x = width * .5f - 110, y = height - 63;
        const float fade = std::clamp(remaining * 4.f, 0.f, 1.f);
        v.Shadow(x, y, 220, 42, 10, 11, fade);
        if (state.toastGood && fade >= .99f) Pattern(v, x, y, 220, 42, green, 127);
        else v.Box(x, y, 220, 42, Alpha(state.toastGood ? green : slate, fade), 10);
        v.Dot(x + 21, y + 21, 12, Alpha(IM_COL32(255, 255, 255, 42), fade));
        v.Center(x + 9, y + 9, 24, 24, state.toastGood ? check : cross, 11, Alpha(paper, fade), fonts.icons);
        v.Text(x + 43, y + 7, state.toast.c_str(), 10, Alpha(paper, fade), fonts.display);
        v.Text(x + 43, y + 23, state.toastDetail.c_str(), 8, Alpha(paper, fade));
        if (v.Hit("Dismiss notification", x + 197, y + 7, 18, 26)) state.toastUntil = 0;
        v.Center(x + 197, y + 7, 18, 26, cross, 7, Alpha(paper, fade), fonts.icons);
    }
    ImGui::End();
    ImGui::GetFont()->Scale = fontScale;
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(4);
}

}
