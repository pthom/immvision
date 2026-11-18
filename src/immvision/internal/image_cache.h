#pragma once
#include "immvision/image.h"
#include "immvision/gl_texture.h"
#include "immvision/internal/gl/short_lived_cache.h"
#include "imgui.h"  // ensure IMGUI_VERSION_NUM is defined for the check below

// since imgui 1.92.8: the renderer backends control the sampling behavior
#if IMGUI_VERSION_NUM >= 19280
#define IMMVISION_SETSAMPLER_VIA_IMGUI
#endif
// since imgui 1.93: a backend may sample with the texture's own parameters (DrawCallback_SetSamplerFromTex)
#if IMGUI_VERSION_NUM >= 19300
#define IMMVISION_SAMPLER_FROM_TEX
#endif

namespace ImmVision
{
    namespace ImageCache
    {
        using KeyType = ImGuiID;

        class ImageTextureCache
        {
        public:
            // members
            struct CachedParams
            {
                // These caches are small and will persist during the application lifetime
                ImageParams* ParamsPtr = nullptr;
                ImVec2 LastDragDelta;
                std::vector<char> FilenameEditBuffer = std::vector<char>(1000, '\0');
                bool   IsMouseDragging = false;
                bool   UserInteractedWithZoom = false;
                bool   IsResizing = false;
                ImVec2 ResizeStartMousePos;
                Size   ResizeStartSize;
                Size PreviousImageSize;
                struct ImageParams  PreviousParams;
            };
            struct CachedImageAndTexture
            {
                // These caches are heavy and will be destroyed
                // if not used (after about 5 seconds)
                ImageBuffer     mImageRgbaCache;             // Image with applied colormap, alpha grid & paper background
                std::unique_ptr<GlTexture> mGlTexture;
            };

            // returns true if new entry
            KeyType GetID(const std::string& id_label, bool use_id_stack);

            bool UpdateCache(KeyType id, const ImageBuffer& image, ImageParams* params, bool userRefresh);
            CachedParams& GetCacheParams(KeyType id);
            CachedImageAndTexture& GetCacheImageAndTexture(KeyType id);

            void ClearImagesCache();

            void OnDeleteImageParams(ImageParams* paramsPtr);

            ImageTextureCache(double cachedImagesTimeToLive): mCachedImagesTimeToLive(cachedImagesTimeToLive) {}
            ~ImageTextureCache();
        private:
            // Methods
            void UpdateLinkedZooms(KeyType id);
            void UpdateLinkedColormapSettings(KeyType id);
            bool AddEntryIfMissing(KeyType key);


            internal::Cache<KeyType, CachedParams> mCacheParams;
            double mCachedImagesTimeToLive = 5.;
            internal::ShortLivedCache<KeyType, CachedImageAndTexture> mCacheImages {mCachedImagesTimeToLive };
        };

        extern ImageTextureCache gImageTextureCache;
        extern bool gImageTextureCacheAlive;

    } // namespace ImageUtils


} // namespace ImmVision
