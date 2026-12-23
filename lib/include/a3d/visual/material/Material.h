//
//  Material.h
//  avara3d
//
//  Created by Morgan Davis on 10/21/16.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_VISUAL_MATERIAL_MATERIAL_H
#define AVARA3D_VISUAL_MATERIAL_MATERIAL_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "a3d/Color.h"
#include "a3d/visual/material/TextureBinding.h"

namespace a3d {

/**
 * @brief Describes the surface appearance and render state of Mesh geometry.
 *
 * Ambient, diffuse, specular, and emission properties can each hold a Color
 * or a TextureBinding, or be empty. Copying a Material copies its bindings
 * and shares the underlying images.
 */
class Material {

public:
    // [Public Types]

    /** @brief Holds a TextureBinding, a constant Color, or std::monostate for an absent property. */
    using Property = std::variant<std::monostate, TextureBinding, Color>;

    /** @brief Identifies one of the material's lighting properties. */
    enum class PropertyType : uint8_t {
        Ambient  = 0, ///< Ambient reflectance.
        Diffuse  = 1, ///< Diffuse reflectance and base surface color.
        Specular = 2, ///< Specular reflectance.
        Emission = 3  ///< Self-emissive surface content.
    };

    /** @brief Selects polygon rasterization mode. */
    enum class FillMode {
        Fill,   ///< Rasterize filled polygons.
        Lines,  ///< Rasterize polygon edges.
        Points  ///< Rasterize polygon vertices as points.
    };

    /** @brief Selects how material alpha participates in render-pass selection. */
    enum class AlphaMode : uint8_t {
        Opaque = 0, ///< Ignore surface alpha and draw opaque fragments.
        Mask   = 1, ///< Discard below alphaCutoff() and draw surviving fragments opaque.
        Blend  = 2  ///< Blend back to front without writing depth.
    };

    /** @brief Selects the blending function used for transparent materials. */
    enum class BlendFunction : uint8_t {
        Disabled,           ///< Do not explicitly enable blending.
        Alpha,              ///< Conventional source-alpha blending.
        Additive,           ///< Add source color to the destination.
        PremultipliedAlpha  ///< Alpha blending for premultiplied source color.
    };

    // [Public Static Member Functions]

    /** @brief Creates an independent Material with the engine's fallback appearance. */
    static Material DefaultMaterial();

    /** @brief Creates a Material containing only the supplied diffuse @p property. */
    static Material DiffuseMaterial(Property property);

    /** @brief Creates a Material containing only the supplied emission @p property. */
    static Material EmissionMaterial(Property property);

    // [Public Lifecycle Functions]

    /** @brief Creates a Material with no lighting properties and default render state. */
    Material();

    /** @brief Creates a Material with the supplied ambient, diffuse, and specular properties. */
    Material(const Property& ambient, const Property& diffuse, const Property& specular);

    /** @brief Creates a Material with the supplied lighting properties. */
    Material(const Property& ambient,
             const Property& diffuse,
             const Property& specular,
             const Property& emission);

    Material(const Material&)            = default;
    Material& operator=(const Material&) = default;

    Material(Material&&) noexcept            = default;
    Material& operator=(Material&&) noexcept = default;

    ~Material() = default;

    // [Public Member Functions]

    /** @brief Returns the optional material name. */
    const std::optional<std::string>& name() const;

    /** @brief Sets the material name. */
    void                              name(const std::string& name);

    /** @brief Returns the ambient material property. */
    const Property&                   ambient() const;

    /** @brief Sets the ambient material property. */
    void                              ambient(const Property& ambient);

    /** @brief Returns the diffuse material property. */
    const Property&                   diffuse() const;

    /** @brief Sets the diffuse material property. */
    void                              diffuse(const Property& diffuse);

    /** @brief Returns the linear RGBA multiplier for a diffuse texture. Defaults to white. */
    const Color&                      diffuseTextureFactor() const;

    /**
     * @brief Multiplies the sampled diffuse RGBA by @p factor before masking or blending.
     *
     * Applies only to a diffuse TextureBinding. Replacing the binding preserves the factor.
     */
    void                              diffuseTextureFactor(const Color& factor);

    /** @brief Returns the specular material property. */
    const Property&                   specular() const;

    /** @brief Sets the specular material property. */
    void                              specular(const Property& specular);

    /** @brief Returns the linear RGB multiplier for a specular texture. Defaults to white. */
    const Color&                      specularTextureFactor() const;

    /**
     * @brief Multiplies the sampled specular RGB by the linear RGB of @p factor.
     *
     * The factor applies only when specular() holds a TextureBinding. Its alpha
     * is ignored. Replacing the binding preserves the factor.
     */
    void                              specularTextureFactor(const Color& factor);

    /** @brief Returns the self-emissive material property. */
    const Property&                   emission() const;

    /**
     * @brief Sets the self-emissive material property.
     *
     * When emission content is present, the standard material shader renders it
     * without evaluating Scene lights.
     */
    void                              emission(const Property& emission);

    /** @brief Returns the Phong specular exponent controlling highlight sharpness. */
    float                             specularExponent() const;

    /** @brief Sets the Phong specular exponent controlling highlight sharpness. */
    void                              specularExponent(float exponent);

    /** @brief Returns whether diffuse content replaces ambient content during lighting. */
    bool                              locksAmbientWithDiffuse() const;

    /** @brief Sets whether diffuse content replaces ambient content during lighting. */
    void                              locksAmbientWithDiffuse(bool flag);

    /** @brief Returns whether both sides of polygons are rendered. */
    bool                              doubleSided() const;

    /** @brief Sets whether both sides of polygons are rendered. */
    void                              doubleSided(bool flag);

    /** @brief Returns the polygon rasterization mode. */
    FillMode                          fillMode() const;

    /**
     * @brief Sets the polygon rasterization mode.
     *
     * Support for non-filled modes is rendering-backend dependent.
     */
    void                              fillMode(FillMode mode);

    /** @brief Returns the alpha render mode. */
    AlphaMode                         alphaMode() const;

    /**
     * @brief Selects the mesh pass. A fractional color alpha alone does not enable blending.
     *
     * Surface alpha comes from emission when present, otherwise from diffuse, with
     * ambient as the fallback. Only Mask uses the cutoff. Blend keeps the depth
     * test setting and disables depth writes.
     */
    void                              alphaMode(AlphaMode mode);

    /** @brief Returns the alpha threshold used by Mask materials. Defaults to 0.5. */
    float                             alphaCutoff() const;

    /** @brief Discards Mask fragments whose alpha is strictly less than @p v. */
    void                              alphaCutoff(float v);

    /** @brief Returns the requested transparent blending function. */
    BlendFunction                     blendFunction() const;

    /**
     * @brief Sets the requested transparent blending function.
     *
     * Opaque and Mask materials render with blending disabled. A Blend material
     * with BlendFunction::Disabled uses conventional alpha blending by default.
     */
    void                              blendFunction(BlendFunction function);

    /** @brief Returns whether depth testing is enabled for the material. */
    bool                              depthTestEnabled() const;

    /** @brief Enables or disables depth testing for the material. */
    void                              depthTestEnabled(bool enabled);

    /** @brief Returns the requested depth-write setting for Opaque and Mask. */
    bool                              depthWriteEnabled() const;

    /** @brief Sets depth writes for Opaque and Mask. Blend always disables depth writes. */
    void                              depthWriteEnabled(bool enabled);

    // [Internal Constants]

    static constexpr std::size_t      PROPERTY_COUNT = 4;

    // [Internal Types]

    using PropertyList = std::array<std::pair<const Property*, PropertyType>, PROPERTY_COUNT>;

    // [Internal Static Member Functions]

    static Material MissingTextureMaterial();
    static Property MissingTextureProperty();

    // [Internal Member Functions]

    PropertyList    properties() const;

private:
    // [Private Member Variables]

    std::optional<std::string> _name;
    Property                   _ambient;
    Property                   _diffuse;
    Color                      _diffuseTextureFactor;
    Property                   _specular;
    Property                   _emission;
    Color                      _specularTextureFactor;
    float                      _specularExponent;
    bool                       _locksAmbientWithDiffuse;
    bool                       _doubleSided;
    FillMode                   _fillMode;
    AlphaMode                  _alphaMode;
    float                      _alphaCutoff;
    BlendFunction              _blendFunction;
    bool                       _depthTestEnabled;
    bool                       _depthWriteEnabled;
};

} // namespace a3d

#endif // AVARA3D_VISUAL_MATERIAL_MATERIAL_H
