#include "HandHud.h"
#include "Config.h"

#include "Scaleform/G/GFx_Viewport.h"

namespace ngvr::handhud
{
    namespace
    {
        using GV = Scaleform::GFx::Value;

        double Num(const GV& a_v)
        {
            if (a_v.IsNumber()) return a_v.GetNumber();
            if (a_v.IsInt()) return a_v.GetInt();
            if (a_v.IsUInt()) return a_v.GetUInt();
            return 0;
        }

        void DumpTree(GV& a_obj, GV& a_root, int a_depth, int a_maxDepth, const std::string& a_path)
        {
            GV count;
            const std::int32_t children = a_obj.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
            for (std::int32_t i = 0; i < children; ++i) {
                GV child, index(i);
                if (!a_obj.Invoke("getChildAt", &child, &index, 1) || child.IsUndefined()) continue;
                GV name, visible, alpha, rect, x, y, w, h;
                child.GetMember("name", &name);
                child.GetMember("visible", &visible);
                child.GetMember("alpha", &alpha);
                const std::string nameText = name.IsString() ? name.GetString() : "?";
                float bx = 0, by = 0, bw = 0, bh = 0;
                if (child.Invoke("getBounds", &rect, &a_root, 1) && rect.IsObject()) {
                    rect.GetMember("x", &x); rect.GetMember("y", &y); rect.GetMember("width", &w); rect.GetMember("height", &h);
                    bx = static_cast<float>(Num(x)); by = static_cast<float>(Num(y)); bw = static_cast<float>(Num(w)); bh = static_cast<float>(Num(h));
                }
                REX::INFO("hud movie: {}{}.{} bounds ({:.0f} {:.0f} {:.0f} {:.0f}) visible {} alpha {:.2f}", std::string(static_cast<std::size_t>(a_depth) * 2, ' '), a_path, nameText, bx, by, bw, bh, visible.IsBoolean() && visible.GetBoolean(), Num(alpha));
                if (a_depth < a_maxDepth) DumpTree(child, a_root, a_depth + 1, a_maxDepth, a_path + "." + nameText);
            }
        }
    }

    void DumpMovie()
    {
        auto* task = F4SE::GetTaskInterface();
        if (!task) return;
        task->AddUITask([] {
            auto* ui = RE::UI::GetSingleton();
            static const RE::BSFixedString hudName("HUDMenu");
            auto menu = ui ? ui->GetMenu(hudName) : nullptr;
            auto* movie = menu ? menu->uiMovie.get() : nullptr;
            if (!movie) { REX::INFO("hud movie: no HUDMenu"); return; }
            Scaleform::GFx::Viewport vp;
            movie->GetViewport(&vp);
            const auto vis = movie->GetVisibleFrameRect();
            GV root;
            if (!movie->GetVariable(&root, "root") || !root.IsObject()) { REX::INFO("hud movie: no root"); return; }
            GV rootCount;
            root.GetMember("numChildren", &rootCount);
            REX::INFO("hud movie: root type {}, numChildren type {} value {}", static_cast<int>(root.GetType()), static_cast<int>(rootCount.GetType()), Num(rootCount));
            REX::INFO("hud movie: viewport buffer {}x{} at ({} {}) size {}x{}; visible frame ({:.0f} {:.0f}) to ({:.0f} {:.0f})", vp.bufferWidth, vp.bufferHeight, vp.left, vp.top, vp.width, vp.height, vis.x1, vis.y1, vis.x2, vis.y2);
            DumpTree(root, root, 0, 3, "root");
        });
    }
}
