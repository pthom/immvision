#include "immvision/inspector.h"
#include "immvision/image.h"
#include "immvision/internal/image_cache.h"
#include "immvision/internal/cv/zoom_pan_transform.h"
#include "immvision/internal/imgui/image_widgets.h"
#include "immvision/internal/gl/gl_provider.h"
#include "immvision/imgui_imm.h"

#include "imgui.h"
#include "imgui_internal.h"
#include <cmath>
#include <optional>

namespace ImmVision
{
    static ImVec2 gInspectorImageSize(0.f, 0.f);

    struct Inspector_ImageAndParams
    {
        ImageCache::KeyType id;
        std::string Label;
        ImageBuffer Image;
        ImageParams Params;

        Point2d InitialZoomCenter = Point2d();
        double InitialZoomRatio = 1.;
        bool HasTexture = false;  // its cache entry and texture exist: made at the next Inspector_Show()
        bool WasSentToTextureCache = false;
    };

    static std::vector<Inspector_ImageAndParams> s_Inspector_ImagesAndParams;
    ImageCache::ImageTextureCache sInspectorImageTextureCache(3600. * 24. * 365. * 10.); // 10 years TTL!
    static size_t s_Inspector_CurrentIndex = 0;
    // The inspector was narrow at the last frame (a phone): the images' options open in a window of their own
    static std::optional<bool> s_Inspector_WasNarrow;

    // In the inspector, we cannot rely on the ID stack, since calls to AddImages will have a different stack
    // than when will later display the image
    static bool sDontUseIdStack = false;


    void Inspector_AddImage(
        const ImageBuffer& image_buf,
        const std::string& legend,
        const std::string& zoomKey,
        const std::string& colormapKey,
        const Point2d & zoomCenter,
        double zoomRatio
    )
    {
        if (image_buf.empty())  // nothing to inspect (and an empty image has no full view to zoom to)
            return;
        ImageBuffer image = image_buf.clone();
        ImageParams params;
        params.ZoomKey = zoomKey;
        params.ColormapKey = colormapKey;
        params.ShowOptionsPanel = true;
        params.ShowOptionsInTooltip = s_Inspector_WasNarrow.value_or(false);

        if (gInspectorImageSize.x > 0.f)
            params.ImageDisplaySize = Size((int)gInspectorImageSize.x, (int)gInspectorImageSize.y);

        std::string label = legend + "##" + std::to_string(s_Inspector_ImagesAndParams.size());
        auto id = sInspectorImageTextureCache.GetID(label, sDontUseIdStack);
        // Its texture is made at the next Inspector_Show(): the app may not run yet (no OpenGL context)
        s_Inspector_ImagesAndParams.push_back({id, label, image, params, zoomCenter, zoomRatio});
    }

    // The images added since the last frame get their cache entry and texture (the filmstrip reads them)
    static void priv_Inspector_CreateTextures()
    {
        for (auto& i : s_Inspector_ImagesAndParams)
        {
            if (i.HasTexture)
                continue;
            sInspectorImageTextureCache.UpdateCache(i.id, i.Image, &i.Params, true);
            i.HasTexture = true;
        }
    }

    static float s_Inspector_ThumbnailHeight = 60.f;

    // Returns the index of the image to suppress, or -1
    int priv_Inspector_ShowFilmstrip()
    {
        int idxSuppress = -1;
        float thumbH = s_Inspector_ThumbnailHeight;

        // Horizontal scrolling child for the filmstrip
        float labelFontSize = ImGui::GetFontSize() * 0.75f;
        float largeScrollbarH = ImGui::GetFontSize() * 1.25f;
        float contentH = thumbH + labelFontSize + ImGui::GetStyle().ItemSpacing.y * 2.f;
        float stripH = contentH + largeScrollbarH;

        // Larger scrollbar for the filmstrip
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, largeScrollbarH);

        ImGui::BeginChild("##filmstrip", ImVec2(0.f, stripH), ImGuiChildFlags_None,
                          ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);

        // Forward mouse wheel to horizontal scroll
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
        {
            float wheel = ImGui::GetIO().MouseWheel + ImGui::GetIO().MouseWheelH;
            if (wheel != 0.f)
                ImGui::SetScrollX(ImGui::GetScrollX() - wheel * thumbH * 0.5f);
        }

        for (size_t i = 0; i < s_Inspector_ImagesAndParams.size(); ++i)
        {
            ImGui::PushID((int)i);

            auto& imageAndParams = s_Inspector_ImagesAndParams[i];
            const bool is_selected = (s_Inspector_CurrentIndex == i);

            auto id = sInspectorImageTextureCache.GetID(imageAndParams.Label, sDontUseIdStack);
            auto& cacheImage = sInspectorImageTextureCache.GetCacheImageAndTexture(id);

            // Compute thumbnail width from aspect ratio
            float imageRatio = cacheImage.mGlTexture->SizeImVec2().x / cacheImage.mGlTexture->SizeImVec2().y;
            if (imageRatio < 0.1f) imageRatio = 1.f; // safety
            float thumbW = imageRatio * thumbH;

            // Total item width: thumbnail + label space
            float labelWidth = ImGui::CalcTextSize(imageAndParams.Label.c_str()).x * (labelFontSize / ImGui::GetFontSize());
            float itemW = std::max(thumbW, std::min(labelWidth, thumbW * 1.5f));

            // All items on one line
            if (i > 0)
                ImGui::SameLine();

            // Draw the thumbnail as a selectable group
            ImGui::BeginGroup();
            {
                ImVec2 thumbTl = ImGui::GetCursorScreenPos();

                // Selectable background (covers thumb + label)
                float totalH = thumbH + labelFontSize + 2.f;
                std::string selId = "##sel_" + std::to_string(i);
                if (ImGui::Selectable(selId.c_str(), is_selected, 0, ImVec2(itemW, totalH)))
                    s_Inspector_CurrentIndex = i;
                ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);

                // Draw thumbnail image on top of selectable (use mipmap filtering for quality)
                using TF = ImmVision_GlProvider::TextureFilter;
                ImmVision_GlProvider::SetTextureFiltering(cacheImage.mGlTexture->TextureId, TF::LinearMipmapLinear, TF::Linear);
                ImVec2 imgTl(thumbTl.x + (itemW - thumbW) * 0.5f, thumbTl.y);
                ImVec2 imgBr(imgTl.x + thumbW, imgTl.y + thumbH);
                bool useTextureOwnSampler = ImageWidgets::PushTextureOwnSampler();
                ImGui::GetWindowDrawList()->AddImage(cacheImage.mGlTexture->TextureId, imgTl, imgBr);
                if (useTextureOwnSampler)
                    ImageWidgets::PopTextureOwnSampler();
                ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);

                // Selected border
                if (is_selected)
                {
#if IMGUI_VERSION_NUM < 19276
                    ImGui::GetWindowDrawList()->AddRect(imgTl, imgBr, IM_COL32(100, 150, 255, 255), 0.f, 0, 2.f);
#else
                    ImGui::GetWindowDrawList()->AddRect(imgTl, imgBr, IM_COL32(100, 150, 255, 255), 0.f, 2.f);
#endif
                }

                // Delete button on hover (drawn via DrawList, subtle circle + "x")
                if (ImGui::IsItemHovered())
                {
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    float radius = ImGui::GetFontSize() * 0.45f;
                    ImVec2 center(std::floor(imgBr.x - radius - 3.f) + 0.5f, std::floor(imgTl.y + radius + 3.f) + 0.5f);

                    // Check if mouse is over the delete circle
                    ImVec2 mouse = ImGui::GetMousePos();
                    float dx = mouse.x - center.x, dy = mouse.y - center.y;
                    bool hoveringBtn = (dx * dx + dy * dy) <= radius * radius;

                    // Draw circle background + "x" with transparency
                    ImU32 bgColor = hoveringBtn ? IM_COL32(200, 60, 60, 200) : IM_COL32(0, 0, 0, 140);
                    ImU32 xColor = IM_COL32(255, 255, 255, hoveringBtn ? 255 : 200);
                    dl->AddCircleFilled(center, radius, bgColor);
                    float cross = radius * 0.45f;
                    center.x -= 0.5f; center.y -= 0.5f;
                    dl->AddLine(ImVec2(center.x - cross, center.y - cross), ImVec2(center.x + cross, center.y + cross), xColor, 1.5f);
                    dl->AddLine(ImVec2(center.x + cross, center.y - cross), ImVec2(center.x - cross, center.y + cross), xColor, 1.5f);

                    if (hoveringBtn && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                        idxSuppress = (int)i;
                }

                // Label below thumbnail (smaller font, clipped to thumbnail width)
                {
                    // Strip ImGui ID suffix (##...) from the label for display
                    std::string displayLabel = imageAndParams.Label;
                    auto hashPos = displayLabel.find("##");
                    if (hashPos != std::string::npos)
                        displayLabel = displayLabel.substr(0, hashPos);

                    ImVec2 labelPos(thumbTl.x, thumbTl.y + thumbH + 1.f);
                    ImGui::GetWindowDrawList()->PushClipRect(
                        labelPos, ImVec2(labelPos.x + itemW, labelPos.y + labelFontSize + 1.f), true);
                    ImGui::GetWindowDrawList()->AddText(
                        ImGui::GetFont(), labelFontSize, labelPos,
                        ImGui::GetColorU32(ImGuiCol_Text), displayLabel.c_str());
                    ImGui::GetWindowDrawList()->PopClipRect();
                }

            }
            ImGui::EndGroup();

            ImGui::PopID();
        }

        ImGui::EndChild();
        ImGui::PopStyleVar(); // ScrollbarSize

        return idxSuppress;
    }

    void priv_Inspector_CleanImagesParams(const ImVec2& imageSize)
    {
        for (auto& i :s_Inspector_ImagesAndParams)
        {
            // Force image size
            i.Params.ImageDisplaySize = Size((int)imageSize.x, (int)imageSize.y);

            // Store in texture cache
            if (! i.WasSentToTextureCache)
            {
                if (i.InitialZoomRatio > 0.)
                {
                    i.Params.ZoomPanMatrix = ZoomPanTransform::MakeZoomMatrix(
                        i.InitialZoomCenter, i.InitialZoomRatio, i.Params.ImageDisplaySize);
                }

                sInspectorImageTextureCache.UpdateCache(i.id, i.Image, &i.Params, true);
                i.WasSentToTextureCache = true;
            }
        }

        // Propagate current options to hidden images
        if (s_Inspector_CurrentIndex < s_Inspector_ImagesAndParams.size())
        {
            const auto& currentParams = s_Inspector_ImagesAndParams[s_Inspector_CurrentIndex].Params;
            for (auto& v : s_Inspector_ImagesAndParams)
            {
                v.Params.ShowImageInfo = currentParams.ShowImageInfo;
                v.Params.ShowPixelInfo = currentParams.ShowPixelInfo;
                v.Params.ShowZoomButtons = currentParams.ShowZoomButtons;
                v.Params.ShowOptionsPanel = currentParams.ShowOptionsPanel;
                v.Params.ShowOptionsInTooltip = currentParams.ShowOptionsInTooltip;
                v.Params.PanWithMouse = currentParams.PanWithMouse;
                v.Params.ZoomWithMouseWheel = currentParams.ZoomWithMouseWheel;
                v.Params.AddWatchedPixelOnDoubleClick = currentParams.AddWatchedPixelOnDoubleClick;
            }
        }
    };

    void priv_DrawTopTitlePanel()
    {
        // Top panel with title and thumbnail size slider
        {
            auto pos = ImGui::GetCursorScreenPos();
            float em = ImGui::GetFontSize();
            float width_right_items = em * 18.f;
            // On a narrow screen (a phone), the controls go on a line of their own, under the title
            float title_width = ImGui::CalcTextSize("ImmVision Inspector").x * 1.1f;
            bool two_lines = title_width + em + width_right_items > ImGui::GetContentRegionAvail().x;

            // Background fill
            ImVec2 tl(pos.x, pos.y - ImGui::GetStyle().ItemSpacing.y);
            ImVec2 br(pos.x + ImGui::GetContentRegionAvail().x, pos.y + ImGui::GetFontSize() + ImGui::GetStyle().ItemSpacing.y * 2.f);
            if (two_lines)
                br.y += ImGui::GetFrameHeightWithSpacing();
            ImGui::GetBackgroundDrawList()->AddLine(ImVec2(tl.x, tl.y), ImVec2(br.x, tl.y), ImGui::GetColorU32(ImGuiCol_Text));
            ImGui::GetBackgroundDrawList()->AddRectFilled(tl, br, ImGui::GetColorU32(ImGuiCol_Header));

            // Title with a slightly bigger font
            ImGui::PushFont(nullptr, em *  1.1f);
            ImGui::Text("ImmVision Inspector");
            ImGui::PopFont();

            // Controls at the right (or under the title)
            ImVec2 pos_right(pos.x + ImGui::GetContentRegionAvail().x - width_right_items, pos.y);
            if (two_lines)
                pos_right = ImVec2(pos.x, pos.y + ImGui::GetTextLineHeightWithSpacing() * 1.1f);
            ImGui::SetCursorScreenPos(pos_right);
            ImGui::Text("Thumbnail size:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(em * 5.4f);
            ImGui::SliderFloat("##thumbsize",  &s_Inspector_ThumbnailHeight, em * 1.5f, em * 28.f, "");
            ImGui::SameLine();
            if (ImGui::Button("Clear images"))
            {
                s_Inspector_ImagesAndParams.clear();
            }
            ImGui::SameLine();

            // Return cursor to correct position
            if (two_lines)
            {
                ImGui::SetCursorScreenPos(ImVec2(pos.x, pos_right.y + ImGui::GetFrameHeightWithSpacing()));
                ImGui::Dummy(ImVec2(0, 0));
            }
            else
            {
                ImGui::SetCursorScreenPos(pos);
                ImGui::NewLine();
            }
        }

    }

    void Inspector_Show()
    {
        ImageWidgets::s_CollapsingHeader_CacheState_Sync = true;
        priv_Inspector_CreateTextures();

        priv_DrawTopTitlePanel();

        //
        // Filmstrip at the top
        //
        int idxSuppress = priv_Inspector_ShowFilmstrip();
        if (idxSuppress >= 0)
            s_Inspector_ImagesAndParams.erase(s_Inspector_ImagesAndParams.begin() + (size_t)idxSuppress);

        ImGui::Separator();

        //
        // Selected image below, using remaining available space
        //
        {
            if (s_Inspector_ImagesAndParams.empty())
                s_Inspector_CurrentIndex = 0;
            else if (s_Inspector_CurrentIndex >= s_Inspector_ImagesAndParams.size())
                s_Inspector_CurrentIndex = s_Inspector_ImagesAndParams.size() - 1;

            if (s_Inspector_CurrentIndex < s_Inspector_ImagesAndParams.size())
            {
                auto& imageAndParams = s_Inspector_ImagesAndParams[s_Inspector_CurrentIndex];

                // Compute image display size from available space
                float emSize = ImGui::GetFontSize();
                // On a narrow screen (a phone), the options open in a window of their own, from the image's options
                // button: a column beside the image would leave the image a sliver. Set when the width crosses the
                // threshold, so that the user may still choose otherwise.
                bool narrow = ImGui::GetContentRegionAvail().x < emSize * 40.f;
                if (s_Inspector_WasNarrow != narrow)
                {
                    for (auto& v : s_Inspector_ImagesAndParams)
                        v.Params.ShowOptionsInTooltip = narrow;
                    s_Inspector_WasNarrow = narrow;
                }
                bool showOptionsColumn = imageAndParams.Params.ShowOptionsPanel && !imageAndParams.Params.ShowOptionsInTooltip;
                float optionsWidth = showOptionsColumn ? emSize * 19.f : 0.f;
                // Reserve space for zoom buttons, pixel info, color widget, etc.
                float imageInfoHeight = emSize * 7.f;

                ImVec2 avail = ImGui::GetContentRegionAvail();
                ImVec2 imageSize(
                    std::max(1.f, avail.x - optionsWidth - emSize),
                    std::max(1.f, avail.y - imageInfoHeight));
                imageAndParams.Params.ImageDisplaySize = Size((int)imageSize.x, (int)imageSize.y);
                gInspectorImageSize = imageSize;

                priv_Inspector_CleanImagesParams(imageSize);
                ImmVision::Image(imageAndParams.Label, imageAndParams.Image, &imageAndParams.Params);
            }
        }

        ImageWidgets::s_CollapsingHeader_CacheState_Sync = false;
    }

    void Inspector_ClearImages()
    {
        s_Inspector_ImagesAndParams.clear();
        sInspectorImageTextureCache.ClearImagesCache();
        s_Inspector_CurrentIndex = 0;
    }

}
