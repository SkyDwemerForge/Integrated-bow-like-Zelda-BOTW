#include "UI/HudRender.h"

#include <d3d11.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <atomic>
#include <cstring>
#include <utility>

#include "HookUtil.hpp"
#include "PCH.h"
#include "UI/HudDrawer.h"
#include "UI/HudFont.h"
#include "UI/HudIcons.h"
#include "UI/HudSnapshot.h"
#include "UI/HudStyle.h"

// Port of Integrated Magics' D3DInitHook and DXGIPresentHook (spec 005, research R1), without input: the bow HUD
// reads no mouse or keyboard, so there is no WndProc hook.
namespace IntegratedBow::Hud::Render {
    namespace {
        ImGuiContext* g_ctx = nullptr;                // NOSONAR
        ID3D11Device* g_device = nullptr;             // NOSONAR
        ID3D11DeviceContext* g_context = nullptr;     // NOSONAR
        std::atomic_bool g_ready{false};              // NOSONAR

        HWND FindGameWindow() {
            struct FindData {
                DWORD pid;
                HWND result;
            };
            FindData fd{GetCurrentProcessId(), nullptr};

            EnumWindows(
                [](HWND hWnd, LPARAM lParam) -> BOOL {
                    auto* data = reinterpret_cast<FindData*>(lParam);
                    DWORD pid = 0;
                    GetWindowThreadProcessId(hWnd, &pid);
                    if (pid != data->pid || !IsWindowVisible(hWnd)) return TRUE;

                    char className[256]{};
                    GetClassNameA(hWnd, className, sizeof(className));
                    if (std::strcmp(className, "Skyrim Special Edition") != 0) return TRUE;

                    data->result = hWnd;
                    return FALSE;
                },
                reinterpret_cast<LPARAM>(&fd));

            return fd.result;
        }

        std::pair<float, float> QueryBackbufferSize() {
            ID3D11RenderTargetView* rtv = nullptr;
            g_context->OMGetRenderTargets(1, &rtv, nullptr);
            if (!rtv) return {0.f, 0.f};

            float w = 0.f;
            float h = 0.f;
            ID3D11Resource* res = nullptr;
            rtv->GetResource(&res);
            if (res) {
                ID3D11Texture2D* tex = nullptr;
                if (SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex)))) {
                    D3D11_TEXTURE2D_DESC desc{};
                    tex->GetDesc(&desc);
                    w = static_cast<float>(desc.Width);
                    h = static_cast<float>(desc.Height);
                    tex->Release();
                }
                res->Release();
            }
            rtv->Release();
            return {w, h};
        }

        struct InitHook {
            static void thunk() {
                func();

                auto* rawDevice = RE::BSGraphics::Renderer::GetDevice();
                if (!rawDevice) {
                    spdlog::error("[HUD] D3D init: BSGraphics::Renderer::GetDevice() returned null; HUD disabled");
                    return;
                }
                g_device = reinterpret_cast<ID3D11Device*>(rawDevice);
                g_device->GetImmediateContext(&g_context);
                if (!g_context) {
                    spdlog::error("[HUD] D3D init: GetImmediateContext failed; HUD disabled");
                    return;
                }

                HWND hwnd = FindGameWindow();
                if (!hwnd) {
                    spdlog::error("[HUD] D3D init: game window not found; HUD disabled");
                    return;
                }

                g_ctx = ImGui::CreateContext();
                ImGui::SetCurrentContext(g_ctx);
                auto& io = ImGui::GetIO();
                io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;
                io.IniFilename = nullptr;
                io.LogFilename = nullptr;

                ImGui_ImplWin32_Init(hwnd);
                ImGui_ImplDX11_Init(g_device, g_context);

                const HudStyle style = Style::Snapshot();
                Font::LoadFromStyle(style);
                Icons::InitBuiltins(g_device, g_context);
                Icons::InitButtons();

                g_ready.store(true);
                spdlog::info("[HUD] graphics ready: {}/4 built-in icons, font {}", Icons::BuiltinCount(),
                             Font::Describe());
            }

            static inline REL::Relocation<void (*)()> func;
        };

        struct PresentHook {
            static void thunk(std::uint32_t a_p1) {
                func(a_p1);

                if (!g_ready.load()) return;

                ImGui::SetCurrentContext(g_ctx);

                const HudStyle style = Style::Snapshot();
                // The font atlas and the textures change only here, before NewFrame.
                Font::RebuildIfNeeded(style);
                Icons::ApplyColorGrading(style.iconColor);
                Icons::PumpUploads();

                ImGui_ImplDX11_NewFrame();
                ImGui_ImplWin32_NewFrame();

                const auto [w, h] = QueryBackbufferSize();
                auto& io = ImGui::GetIO();
                if (w > 0.f && h > 0.f) io.DisplaySize = {w, h};
                // Spec 006: the popup's cursor and hit test run on the main thread with this size.
                Screen::g_w.store(io.DisplaySize.x, std::memory_order_relaxed);
                Screen::g_h.store(io.DisplaySize.y, std::memory_order_relaxed);

                ImGui::NewFrame();
                const HudSnapshot hud = Snapshot::Read();
                Drawer::Draw(hud, style, io.DisplaySize.x, io.DisplaySize.y, io.DeltaTime);
                const SetsSnapshot sets = Snapshot::ReadSets();
                Drawer::DrawPopup(Snapshot::ReadPopup(), sets, style, io.DisplaySize.x, io.DisplaySize.y);
                Drawer::DrawWheel(Snapshot::ReadWheel(), sets, style, io.DisplaySize.x, io.DisplaySize.y);
                ImGui::EndFrame();
                ImGui::Render();
                ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            }

            static inline REL::Relocation<void (*)(std::uint32_t)> func;
        };
    }

    void Install() {
        Hook::stl::write_call<InitHook>(REL::RelocationID(75595, 77226), REL::VariantOffset(0x9, 0x275, 0x9));
        spdlog::info("[Hooks] HUD D3D init hook installed");
        Hook::stl::write_call<PresentHook>(REL::RelocationID(75461, 77246), REL::VariantOffset(0x9, 0x9, 0x15));
        spdlog::info("[Hooks] HUD present hook installed");
    }
}
