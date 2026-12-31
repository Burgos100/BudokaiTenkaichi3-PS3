#include "ps3make.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

#ifdef _WIN32
#define FONT_SECTION ".section .rdata,\"dr\"\n"
#else
#define FONT_SECTION ".section .rodata\n"
#endif
asm(FONT_SECTION
    ".global pkg_anton, pkg_anton_end, pkg_dejavu, pkg_dejavu_end\n"
    "pkg_anton: .incbin \"port/third_party/fonts/anton/Anton-Regular.ttf\"\n"
    "pkg_anton_end:\n"
    "pkg_dejavu: .incbin \"port/third_party/fonts/dejavu/DejaVuSansCondensed.ttf\"\n"
    "pkg_dejavu_end:\n.text\n");
extern "C" const unsigned char pkg_anton[], pkg_anton_end[], pkg_dejavu[], pkg_dejavu_end[];

namespace fs = std::filesystem;

namespace {

constexpr int kWidth = 880, kHeight = 560;
constexpr float kLeft = 320, kMargin = 40, kContent = 480, kButtonY = 476;
constexpr ImU32 kOrange = IM_COL32(242, 112, 29, 255), kBlue = IM_COL32(20, 40, 95, 255);
constexpr ImU32 kDrop = IM_COL32(29, 55, 128, 255), kDash = IM_COL32(111, 143, 224, 255);
constexpr ImU32 kText = IM_COL32(243, 246, 255, 255), kMuted = IM_COL32(180, 195, 238, 255);
constexpr ImU32 kYellow = IM_COL32(255, 196, 46, 255), kButton = IM_COL32(42, 71, 150, 255);
constexpr ImU32 kRed = IM_COL32(200, 35, 28, 255);

enum class Page { Pick, Creating, Done, Error };

std::string env(const char *name) {
    const char *value = SDL_getenv(name);
    return value ? value : "";
}

bool spanish_locale() {
    int count = 0;
    SDL_Locale **locales = SDL_GetPreferredLocales(&count);
    bool es = count && std::strcmp(locales[0]->language, "es") == 0;
    SDL_free(locales);
    return es;
}

std::string open_folder_url(const fs::path &path) {
    const std::string name = path.generic_u8string();
    std::string url = "file://";
#ifdef _WIN32
    if (name.rfind("//", 0) == 0) {
        url = "file:";
    } else {
        url += '/';
    }
#endif
    const char hex[] = "0123456789ABCDEF";
    for (unsigned char c : name) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            std::strchr("-._~/:", c)) {
            url += char(c);
        } else {
            url += '%';
            url += hex[c >> 4];
            url += hex[c & 15];
        }
    }
    return url;
}

void star(ImDrawList &draw, ImVec2 center, float radius, ImU32 color) {
    ImVec2 points[10];
    for (int i = 0; i < 10; ++i) {
        const float angle = (i - 2.5f) * 0.62831853f;
        const float r = radius * (i % 2 ? 0.43f : 1.0f);
        points[i] = {center.x + r * std::cos(angle), center.y + r * std::sin(angle)};
    }
    draw.AddConcavePolyFilled(points, 10, color);
}

struct Window {
    SDL_Window *window;
    SDL_Renderer *renderer;
    const fs::path beside;
    fs::path image, folder, output;
    const std::string testIso = env("BT3_PKG_ISO"), shot = env("BT3_PKG_SHOT");
    const bool autoQuit = env("BT3_PKG_QUIT") == "1", testCancel = env("BT3_PKG_CANCEL") == "1";
    bool es, quit = false, closeAfterJob = false, autoStart = false;
    bool isoOk = false, original = true, spaceOk = false, folderOk = false, hoveringDrop = false;
    bool dialogOpen = false, folderDialog = false, dialogReady = false, dialogError = false;
    bool shotFailed = false, captured[5] = {};
    uint64_t available = 0, started = 0, needed = kPkgMinSpace;
    const Uint32 wakeEvent = SDL_RegisterEvents(1);
    std::string isoError, error, dialogPath, dialogStart;
    bool pickNotice = false, doneNotice = false;
    Page page = Page::Pick;
    float scale = 1;
    ImFont *anton;

    struct Job {
        PkgStep step = PkgStep::Check;
        uint64_t bytes = 0, total = 0, version = 0, writingSince = 0;
        bool finished = false, ok = false, cancelled = false;
        std::string error;
    } job, shown;
    std::mutex lock;
    std::condition_variable resume;
    bool cancel = false, atHalf = false, halfShown = false;
    std::thread worker;

    Window(SDL_Window *w, SDL_Renderer *r, const fs::path &directory, ImFont *title)
        : window(w), renderer(r), beside(directory), folder(directory),
          es(env("BT3_PKG_LANG") == "es" || (env("BT3_PKG_LANG") != "en" && spanish_locale())), anton(title) {
        if (const auto out = env("BT3_PKG_OUT"); !out.empty()) {
            folder = fs::absolute(fs::u8path(out));
        }
        refresh_space();
        if (!testIso.empty()) {
            select(fs::u8path(testIso));
            autoStart = true;
        } else {
            try {
                if (auto found = FindPkgIso(beside); !found.empty()) {
                    select(found);
                }
            } catch (const fs::filesystem_error &) {
                pickNotice = true;
            }
        }
    }

    ~Window() {
        if (worker.joinable()) {
            request_cancel();
            worker.join();
        }
    }

    const char *tr(const char *spanish, const char *english) const { return es ? spanish : english; }
    ImVec2 xy(float x, float y) const { return {x * scale, y * scale}; }

    std::string localized_error(const std::string &message) const {
        if (size_t half = message.find(" / "); half != std::string::npos && message.rfind("This ISO", 0) == 0) {
            return es ? message.substr(half + 3) : message.substr(0, half);
        }
        if (message.rfind("Invalid or truncated ISO", 0) == 0 || message.rfind("Could not open ISO", 0) == 0) {
            return tr("La ISO está dañada o no se puede leer. Elige otra copia de tu disco.",
                      "The ISO is damaged or unreadable. Choose another copy of your disc.");
        }
        if (message.rfind("Missing or invalid game file", 0) == 0) {
            return tr("Faltan archivos en game/. Descomprime el ZIP completo junto al programa.",
                      "Files are missing from game/. Unpack the entire ZIP next to the program.");
        }
        if (message.rfind("Not enough disk space", 0) == 0) {
            return tr("Falta espacio. Libera espacio o elige otra carpeta.",
                      "There is not enough space. Free up space or choose another folder.");
        }
        if (message.rfind("Output already exists", 0) == 0) {
            return tr("Ya existe un PKG con ese nombre. Vuelve e inténtalo de nuevo.",
                      "A PKG with that name already exists. Go back and try again.");
        }
        return tr("No se pudo crear el PKG. Revisa el espacio y los permisos de la carpeta o elige otra.",
                  "The PKG could not be created. Check the folder's free space and permissions or choose another folder.");
    }

    void wake() const {
        if (wakeEvent != Uint32(-1)) {
            SDL_Event event{};
            event.type = wakeEvent;
            SDL_PushEvent(&event);
        }
    }

    void select(const fs::path &path) {
        image = path;
        isoOk = false;
        isoError.clear();
        pickNotice = false;
        try {
            PkgDisc disc = CheckPkgIso(image);
            needed = disc.space;
            original = disc.original;
            isoOk = true;
        } catch (const std::exception &e) {
            isoError = e.what();
        }
        refresh_space();
    }

    void refresh_space() {
        std::error_code ec;
        auto space = fs::space(folder, ec);
        folderOk = !ec && fs::is_directory(folder, ec);
        available = folderOk ? space.available : 0;
        spaceOk = available >= needed;
    }

    static void SDLCALL dialog_done(void *data, const char *const *files, int) {
        auto &app = *static_cast<Window *>(data);
        std::lock_guard<std::mutex> guard(app.lock);
        app.dialogPath = files && files[0] ? files[0] : "";
        app.dialogError = !files;
        app.dialogReady = true;
        app.wake();
    }

    void browse(bool folders) {
        static const SDL_DialogFileFilter filters[] = {{"ISO", "iso"}};
        pickNotice = false;
        dialogOpen = true;
        folderDialog = folders;
        dialogStart = (folders || image.empty() ? folder : image.parent_path()).u8string();
        if (folders) {
            SDL_ShowOpenFolderDialog(dialog_done, this, window, dialogStart.c_str(), false);
        } else {
            SDL_ShowOpenFileDialog(dialog_done, this, window, filters, 1, dialogStart.c_str(), false);
        }
    }

    void request_cancel() {
        std::lock_guard<std::mutex> guard(lock);
        cancel = true;
        ++job.version;
        wake();
        resume.notify_one();
    }

    void request_close() {
        if (page == Page::Creating || dialogOpen) {
            closeAfterJob = true;
            request_cancel();
        } else {
            quit = true;
        }
    }

    void start() {
        try {
            output = folder / "BT3P00001.pkg";
            for (unsigned n = 2; fs::exists(fs::symlink_status(output)); ++n) {
                output = folder / ("BT3P00001 (" + std::to_string(n) + ").pkg");
            }
            {
                std::lock_guard<std::mutex> guard(lock);
                cancel = atHalf = halfShown = false;
                job = shown = {};
            }
            started = SDL_GetTicks();
            worker = std::thread([this] {
                std::string failure;
                bool ok = false;
                try {
                    uint64_t notifyAt = 0;
                    ok = MakePkg(beside, image, output, [&](PkgStep step, uint64_t bytes, uint64_t total) {
                        std::unique_lock<std::mutex> guard(lock);
                        bool changedStep = job.step != step;
                        uint64_t now = SDL_GetTicks();
                        if (total && !job.writingSince) {
                            job.writingSince = now;
                        }
                        job.step = step;
                        job.bytes = bytes;
                        job.total = total;
                        if (changedStep || now >= notifyAt) {
                            ++job.version;
                            wake();
                            notifyAt = now + 100;
                        }
                        if ((!shot.empty() || testCancel) && !halfShown && total && bytes >= (total + 1) / 2) {
                            atHalf = true;
                            ++job.version;
                            wake();
                            resume.wait(guard, [&] { return halfShown || cancel; });
                        }
                        return !cancel;
                    });
                } catch (const std::exception &e) {
                    failure = e.what();
                }
                std::lock_guard<std::mutex> guard(lock);
                job.finished = true;
                job.ok = ok;
                job.cancelled = !ok && failure.empty();
                job.error = std::move(failure);
                ++job.version;
                wake();
            });
            page = Page::Creating;
        } catch (const std::exception &e) {
            error = e.what();
            page = Page::Error;
        }
    }

    bool sync() {
        bool dirty = false, picked = false, failed = false, finished = false;
        std::string path;
        {
            std::lock_guard<std::mutex> guard(lock);
            if (dialogReady) {
                dialogReady = dialogOpen = false;
                picked = dirty = true;
                failed = dialogError;
                path.swap(dialogPath);
            }
            if (shown.version != job.version) {
                shown = job;
                dirty = true;
                finished = shown.finished && worker.joinable();
            }
        }
        if (picked) {
            if (closeAfterJob) {
                quit = true;
            } else if (failed) {
                pickNotice = true;
            } else if (!path.empty() && folderDialog) {
                folder = fs::absolute(fs::u8path(path));
                refresh_space();
            } else if (!path.empty()) {
                select(fs::u8path(path));
            }
        }
        if (finished) {
            worker.join();
            page = shown.ok ? Page::Done : Page::Error;
            error = shown.cancelled ? "cancelled" : shown.error;
            quit = closeAfterJob;
        }
        return dirty;
    }

    void resize() {
        float density = SDL_GetWindowPixelDensity(window);
        float display = SDL_GetWindowDisplayScale(window);
        float size = density > 0 && display > 0 ? display / density : 1;
        SDL_SetWindowSize(window, int(std::round(kWidth * size)), int(std::round(kHeight * size)));
    }

    bool event(const SDL_Event &event) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            request_close();
            break;
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            resize();
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            if (page == Page::Pick) {
                refresh_space();
            }
            break;
        case SDL_EVENT_DROP_POSITION:
            hoveringDrop = event.drop.x >= (kLeft + kMargin) * scale && event.drop.x <= (kWidth - kMargin) * scale &&
                           event.drop.y >= 155 * scale && event.drop.y <= 279 * scale;
            break;
        case SDL_EVENT_DROP_COMPLETE:
            hoveringDrop = false;
            break;
        case SDL_EVENT_DROP_FILE:
            if (page == Page::Pick && !dialogOpen && event.drop.data) {
                select(fs::u8path(event.drop.data));
            }
            hoveringDrop = false;
            break;
        }
        return event.type != wakeEvent;
    }

    void ball(ImDrawList &draw, int stars, float x, float y, float lit) const {
        const auto center = xy(x, y);
        float r = 39 * scale;
        constexpr ImU32 off = IM_COL32(201, 83, 13, 255), faint = IM_COL32(171, 69, 13, 255);
        auto marks = [&](ImU32 color) {
            for (int i = 0; i < stars; ++i) {
                float angle = i * 6.2831853f / (stars == 7 ? 6 : stars) - 1.5707963f;
                float spread = (stars == 1 || i == 6) ? 0 : (stars == 2 ? 11 : 16) * scale;
                if (stars == 2) {
                    angle += 1.5707963f;
                }
                star(draw, {center.x + spread * std::cos(angle), center.y + spread * std::sin(angle)},
                     (stars == 1 ? 11 : 7.5f) * scale, color);
            }
        };
        draw.AddCircleFilled(center, r, off, 64);
        marks(faint);
        if (lit > 0) {
            draw.PushClipRect({center.x - r - 1, lit < 1 ? center.y + r - 2 * r * lit : center.y - r - 1},
                              {center.x + r + 1, center.y + r + 1}, true);
            draw.AddCircleFilled(center, r, IM_COL32(245, 154, 18, 255), 64);
            draw.AddCircleFilled(xy(x - 2, y - 2), 36 * scale, IM_COL32(252, 176, 28, 255), 64);
            draw.AddCircleFilled(xy(x - 4, y - 5), 32 * scale, kYellow, 64);
            draw.AddCircleFilled(xy(x - 8, y - 8), 25 * scale, IM_COL32(255, 214, 78, 255), 64);
            draw.AddCircleFilled(xy(x - 12, y - 12), 18 * scale, IM_COL32(255, 229, 138, 255), 48);
            draw.AddEllipseFilled(xy(x - 16, y - 21), xy(8, 3.5f), IM_COL32_WHITE, -0.5f, 24);
            marks(kRed);
            draw.PopClipRect();
        }
    }

    void spheres(ImDrawList &draw, double fraction) const {
        const int ring[] = {1, 2, 3, 5, 6, 7};
        for (int i = 0; i < 6; ++i) {
            float angle = i * 1.04719755f - 1.5707963f;
            ball(draw, ring[i], 160 + 103 * std::cos(angle), 280 + 103 * std::sin(angle),
                 float(std::clamp(fraction * 7 - ring[i] + 1, 0.0, 1.0)));
        }
        ball(draw, 4, 160, 280, float(std::clamp(fraction * 7 - 3, 0.0, 1.0)));
    }

    void label(float x, float y, const std::string &text, float size = 18, ImU32 color = kText,
               float width = kContent, float height = 0, ImFont *font = nullptr) const {
        ImGui::PushFont(font, size);
        auto *draw = ImGui::GetWindowDrawList();
        if (height) {
            draw->PushClipRect(xy(x, y), xy(x + width, y + height), true);
        }
        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), xy(x, y), color, text.c_str(), nullptr, width * scale);
        if (height) {
            draw->PopClipRect();
            if (ImGui::IsMouseHoveringRect(xy(x, y), xy(x + width, y + height)) &&
                ImGui::CalcTextSize(text.c_str(), nullptr, false, width * scale).y > height * scale) {
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(520 * scale);
                ImGui::TextUnformatted(text.c_str());
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
        }
        ImGui::PopFont();
    }

    bool button(float x, float y, float w, const char *text, bool primary = false, float h = 44) const {
        ImGui::SetCursorPos(xy(x, y));
        ImGui::PushStyleColor(ImGuiCol_Button, primary ? kYellow : kButton);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, primary ? IM_COL32(255, 217, 111, 255) : IM_COL32(54, 85, 166, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, primary ? IM_COL32(242, 174, 15, 255) : kDrop);
        ImGui::PushStyleColor(ImGuiCol_Text, primary ? kBlue : kText);
        ImGui::PushFont(nullptr, h < 40 ? 16 : 18);
        bool clicked = ImGui::Button(text, xy(w, h));
        ImGui::PopFont();
        ImGui::PopStyleColor(4);
        return clicked;
    }

    void dropzone(ImDrawList &draw, float x, const char *title) {
        ImGui::SetCursorPos(xy(x, 155));
        bool clicked = ImGui::InvisibleButton("##iso", xy(kContent, 124), ImGuiButtonFlags_EnableNav);
        bool focus = hoveringDrop || ImGui::IsItemFocused();
        draw.AddRectFilled(xy(x, 155), xy(x + kContent, 279), kDrop);
        for (float i = 0; i < kContent; i += 13) {
            float end = std::min(i + 8, kContent);
            draw.AddLine(xy(x + i, 155), xy(x + end, 155), focus ? kYellow : kDash, 2 * scale);
            draw.AddLine(xy(x + i, 279), xy(x + end, 279), focus ? kYellow : kDash, 2 * scale);
        }
        for (float i = 0; i < 124; i += 13) {
            float end = 155 + std::min(i + 8, 124.0f);
            draw.AddLine(xy(x, 155 + i), xy(x, end), focus ? kYellow : kDash, 2 * scale);
            draw.AddLine(xy(x + kContent, 155 + i), xy(x + kContent, end), focus ? kYellow : kDash, 2 * scale);
        }
        label(x + 22, 186, title, 24);
        label(x + 22, 223, tr("o haz clic para buscarla", "or click to browse"), 16, kMuted);
        if (clicked) {
            browse(false);
        }
    }

    void band(ImDrawList &draw, float x, float y, float height, const std::string &message) const {
        draw.AddRectFilled(xy(x, y), xy(x + kContent, y + height), kRed);
        label(x + 12, y + 9, message, 18, kText, kContent - 24);
    }

    void pick(ImDrawList &draw, float x) {
        label(x, 104, tr("Usa tu ISO de USA: original, traducida o modificada.",
                         "Use your USA ISO: original, translated or modified."));
        ImGui::BeginDisabled(dialogOpen);
        dropzone(draw, x, tr("Suelta aquí tu ISO", "Drop your ISO here"));
        if (isoOk) {
            label(x, 296, original ? tr("Disco correcto", "Disc verified")
                                   : tr("ISO modificada: sirve, pero algo podría fallar.", "Modified ISO: it works, but something may fail."));
            label(x, 320, image.filename().u8string(), 16, kMuted, kContent, 36);
        } else if (!isoError.empty()) {
            band(draw, x, 291, 60, localized_error(isoError));
        } else if (pickNotice) {
            band(draw, x, 291, 60,
                 tr("No se pudo abrir el selector. Puedes soltar tu ISO en la ventana.",
                    "The file picker could not open. You can drop your ISO onto the window."));
        }
        label(x, 365, tr("Se guardará en", "Will be saved in"));
        label(x, 391, folder.u8string(), 16, kMuted, 362, 37);
        if (button(738, 371, 102, tr("Cambiar", "Change"), false, 34)) {
            browse(true);
        }
        char amount[80];
        std::snprintf(amount, sizeof(amount), tr("%.1f GB libres. Hacen falta %.1f GB", "%.1f GB free. %.1f GB needed"),
                      double(available) / 1e9, double(needed) / 1e9);
        std::string space = amount;
        if (es) {
            for (size_t i = 1; i + 1 < space.size(); ++i) {
                if (space[i] == '.' && std::isdigit((unsigned char)space[i + 1])) {
                    space[i] = ',';
                }
            }
        }
        space += '.';
        if (!folderOk) {
            band(draw, x, 429, 36, tr("Elige una carpeta disponible.", "Choose an available folder."));
        } else if (spaceOk) {
            label(x, 437, space, 16, kMuted);
        } else {
            band(draw, x, 429, 36, space);
        }
        ImGui::BeginDisabled(!isoOk || !spaceOk);
        if (button(674, kButtonY, 166, tr("Crear PKG", "Create PKG"), true)) {
            start();
        }
        ImGui::EndDisabled();
        ImGui::EndDisabled();
    }

    void creating(float x, double progress, bool stopping) {
        const char *step = tr("Revisando el disco…", "Checking the disc…");
        switch (shown.step) {
        case PkgStep::Check: break;
        case PkgStep::Letters: step = tr("Preparando el menú…", "Preparing the menu…"); break;
        case PkgStep::Share: step = tr("Juntando las voces repetidas…", "Joining the repeated voices…"); break;
        case PkgStep::Data: step = tr("Revisando los datos para el online…", "Checking the data for online play…"); break;
        case PkgStep::Read: step = tr("Leyendo los archivos…", "Reading the files…"); break;
        case PkgStep::Write: step = tr("Guardando el PKG…", "Saving the PKG…"); break;
        }
        label(x, 128, stopping ? tr("Cancelando…", "Cancelling…") : step);
        label(x, 172, std::to_string(int(progress * 100 + 0.00001)) + " %", 96, kYellow, kContent, 0, anton);
        std::string time = tr("Calculando el tiempo restante…", "Estimating time left…");
        uint64_t now = SDL_GetTicks();
        if (progress > 0 && now > shown.writingSince && shown.writingSince >= started) {
            double seconds = (now - shown.writingSince) / 1000.0 * (1 - progress) / progress;
            auto remaining = static_cast<unsigned long long>(std::ceil(seconds));
            char duration[64];
            std::snprintf(duration, sizeof(duration), tr("Tiempo restante: %llu min %02llu s", "Time left: %llu min %02llu s"),
                          remaining / 60, remaining % 60);
            time = duration;
        }
        label(x, 318, time, 16, kMuted);
        ImGui::BeginDisabled(stopping);
        if (button(704, kButtonY, 136, tr("Cancelar", "Cancel"))) {
            request_cancel();
        }
        ImGui::EndDisabled();
    }

    void done(float x) {
        label(x, 124, output.u8string(), 16, kMuted, kContent, 56);
        if (button(x, 191, 158, tr("Abrir carpeta", "Open folder"), false, 34)) {
            if (!SDL_OpenURL(open_folder_url(folder).c_str())) {
                doneNotice = true;
            }
        }
        if (doneNotice) {
            label(x, 241, tr("Abre la carpeta que aparece arriba.", "Open the folder shown above."), 16, kMuted);
        }
        std::error_code ec;
        label(x, 277, fs::file_size(output, ec) > kPkgFat32 && !ec
                          ? tr("1. Pesa más de 4 GB: cópialo por red a /dev_hdd0/packages.",
                               "1. It is over 4 GB: copy it over the network to /dev_hdd0/packages.")
                          : tr("1. Copia el PKG a la raíz de un pendrive FAT32.",
                               "1. Copy the PKG to the root of a FAT32 USB drive."));
        label(x, 316, tr("2. En la PS3, activa HEN y abre Package Manager > Install Package Files.",
                         "2. On the PS3, enable HEN and open Package Manager > Install Package Files."));
        label(x, 374, tr("3. Elige ", "3. Choose ") + output.filename().u8string() +
                      tr(" y abre el juego desde la columna Juego.", " and launch the game from the Game column."));
        if (button(716, kButtonY, 124, tr("Cerrar", "Close"), true)) {
            quit = true;
        }
    }

    void failed(ImDrawList &draw, float x) {
        if (error == "cancelled") {
            label(x, 128, tr("No quedó ningún archivo a medias.", "No unfinished file was left behind."));
        } else {
            band(draw, x, 128, 66, localized_error(error));
        }
        if (button(592, kButtonY, 112, tr("Volver", "Back"), true)) {
            page = Page::Pick;
            refresh_space();
        }
        if (button(716, kButtonY, 124, tr("Cerrar", "Close"))) {
            quit = true;
        }
    }

    void screenshot(int slot, const char *suffix) {
        if (shot.empty() || captured[slot]) {
            return;
        }
        captured[slot] = true;
        SDL_Surface *pixels = SDL_RenderReadPixels(renderer, nullptr);
        if (!pixels || !SDL_SaveBMP(pixels, (shot + suffix + ".bmp").c_str())) {
            std::fprintf(stderr, "%s\n", SDL_GetError());
            shotFailed = true;
        }
        SDL_DestroySurface(pixels);
    }

    void frame(bool firstCreating) {
        bool midpoint, stopping;
        {
            std::lock_guard<std::mutex> guard(lock);
            midpoint = !firstCreating && atHalf && !halfShown && !cancel;
            stopping = cancel;
            if (midpoint) {
                shown = job;
            }
        }
        const Page drawn = page;
        const double progress = midpoint ? 0.5 : shown.total ? double(shown.bytes) / shown.total : 0;
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        const auto size = ImGui::GetIO().DisplaySize;
        scale = size.x > 0 ? size.x / kWidth : 1;
        ImGuiStyle &style = ImGui::GetStyle();
        style.FontScaleDpi = scale;
        style.FrameRounding = 4 * scale;
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize(size);
        ImGui::Begin("##pkg", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
        auto &draw = *ImGui::GetWindowDrawList();
        draw.AddRectFilled({0, 0}, {kLeft * scale, size.y}, kOrange); // the clear colour is the other side's
        spheres(draw, drawn == Page::Done ? 1 : drawn == Page::Creating ? progress :
                      (drawn == Page::Pick && isoOk ? 1.0 / 7 : 0));
        if (button(754, 25, 86, tr("English", "Español"), false, 30)) {
            es = !es;
        }
        const float x = kLeft + kMargin;
        const char *title = "";
        switch (drawn) {
        case Page::Pick: title = tr("Crea tu PKG", "Create your PKG"); break;
        case Page::Creating: title = tr("Creando tu PKG", "Creating your PKG"); break;
        case Page::Done: title = tr("PKG listo", "PKG ready"); break;
        case Page::Error:
            title = error == "cancelled" ? tr("PKG cancelado", "PKG cancelled") : tr("Algo salió mal", "Something went wrong");
            break;
        }
        label(x, 18, title, 58, kText, 388, 0, anton);
        switch (drawn) {
        case Page::Pick: pick(draw, x); break;
        case Page::Creating: creating(x, progress, stopping); break;
        case Page::Done: done(x); break;
        case Page::Error: failed(draw, x); break;
        }
        ImGui::End();
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 20, 40, 95, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        const char *suffix[] = {"_elegir", "_creando", "_listo", "_error"};
        screenshot(int(drawn), suffix[int(drawn)]);
        if (midpoint && drawn == Page::Creating) {
            screenshot(4, "_50");
        }
        SDL_RenderPresent(renderer);
        if (midpoint && drawn == Page::Creating) {
            std::lock_guard<std::mutex> guard(lock);
            halfShown = true;
            cancel |= testCancel;
            resume.notify_one();
        }
        if (drawn == Page::Pick && autoStart) {
            autoStart = false;
            if (isoOk && spaceOk) {
                start();
            } else {
                page = Page::Error;
                error = !isoOk ? isoError : folderOk ? "Espacio insuficiente" : "";
            }
        }
        if (autoQuit && (drawn == Page::Done || drawn == Page::Error)) {
            quit = true;
        }
    }

    int run() {
        resize();
        SDL_ShowWindow(window);
        bool dirty = true, followInput = false;
        Page lastDrawn = Page::Pick;
        while (!quit) {
            bool firstCreating = page == Page::Creating && lastDrawn != page;
            if (!firstCreating && sync()) {
                dirty = true;
            }
            if (quit) {
                break;
            }
            if (dirty) {
                Page previous = page;
                bool priorLanguage = es;
                frame(firstCreating);
                lastDrawn = previous;
                dirty = page != previous || es != priorLanguage || firstCreating;
                if (dirty || quit) {
                    continue;
                }
            }
            SDL_Event ev;
            if (SDL_WaitEventTimeout(&ev, followInput ? 16 : 250)) {
                dirty = event(ev) || followInput;
                followInput = ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_KEY_UP ||
                              ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP;
            } else {
                dirty = followInput;
                followInput = false;
            }
        }
        return page == Page::Done && !shotFailed ? 0 : 1;
    }
};

} // namespace

int RunPkgWindow(const fs::path &beside) {
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "No display / Sin pantalla: %s\nUse / Usa: bt3-make-pkg image.iso [output.pkg]\n", SDL_GetError());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "bt3-make-pkg", SDL_GetError(), nullptr);
        return 1;
    }
    SDL_Window *window = SDL_CreateWindow("Budokai Tenkaichi 3 (PS3)", kWidth, kHeight,
                                          SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (window && !renderer) {
        renderer = SDL_CreateRenderer(window, "software");
    }
    int result = 1;
    if (renderer) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImFontConfig font;
        font.FontDataOwnedByAtlas = false;
        io.FontDefault = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char *>(pkg_dejavu),
                                                      int(pkg_dejavu_end - pkg_dejavu), 18, &font);
        ImFont *anton = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char *>(pkg_anton),
                                                     int(pkg_anton_end - pkg_anton), 44, &font);
        ImGuiStyle &style = ImGui::GetStyle();
        style.WindowPadding = {0, 0};
        style.WindowBorderSize = 0;
        style.Colors[ImGuiCol_NavCursor] = ImGui::ColorConvertU32ToFloat4(kYellow);
        ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
        ImGui_ImplSDLRenderer3_Init(renderer);
        SDL_SetEventEnabled(SDL_EVENT_DROP_FILE, true);
        SDL_SetEventEnabled(SDL_EVENT_DROP_POSITION, true);
        SDL_SetEventEnabled(SDL_EVENT_DROP_COMPLETE, true);
        try {
            Window app(window, renderer, beside, anton);
            result = app.run();
        } catch (const std::exception &e) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "bt3-make-pkg", e.what(), window);
        }
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    } else {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "bt3-make-pkg", SDL_GetError(), window);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
