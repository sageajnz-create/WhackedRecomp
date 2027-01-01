#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct Nv2aVertexDecl {
    struct Element {
        uint8_t stream = 0;
        uint8_t reg = 0;      // NV2A input reg v[0..15]
        uint8_t type = 0;     // D3DVSDT_*
        uint16_t offset = 0;  // byte offset inside stream
    };
    std::vector<Element> elements;
    uint32_t stream_strides[4]{};
    bool is_fvf = false;
    uint32_t fvf = 0;
};

struct Nv2aCompiledVS {
    void* dx_vs = nullptr;           // ID3D11VertexShader* (Windows D3D11)
    void* dx_il = nullptr;           // ID3D11InputLayout*  (Windows D3D11)
    uint32_t gl_vs = 0;              // GLuint shader (OpenGL 3.3)
    Nv2aVertexDecl decl;             // Needed by GL backend for vertex attrib binding
    bool is_screenspace = false;
    uint64_t key = 0;
};

struct Nv2aCompiledPS {
    void* dx_ps = nullptr;           // ID3D11PixelShader*  (Windows D3D11)
    uint32_t gl_ps = 0;              // GLuint shader (OpenGL 3.3)
    uint32_t tex_modes = 0;          // PSTextureModes (5 bits per stage 0..3)
    uint8_t  tex_is_cube_mask = 0;
    uint8_t  tex_is_volume_mask = 0;
    uint64_t key = 0;
};

struct Nv2aFFPSKey {
    uint32_t stage_color_op[4]{};
    uint32_t stage_color_arg1[4]{};
    uint32_t stage_color_arg2[4]{};
    uint32_t stage_alpha_op[4]{};
    uint32_t stage_alpha_arg1[4]{};
    uint32_t stage_alpha_arg2[4]{};
    uint8_t  tex_bound_mask = 0;
    uint8_t  tex_is_cube_mask = 0;
    uint8_t  tex_is_volume_mask = 0;
    uint8_t  alpha_test_enable = 0;
    uint8_t  alpha_func = 8; // D3DCMP_ALWAYS
    uint8_t  fog_enable = 0;
    uint8_t  lighting_enable = 0;
    uint8_t  has_diffuse = 1;
    uint8_t  has_specular = 0;
};

// Strip unused TSS stages, unused operands, unmasked high arg bits, disabled alpha func,
// unused lighting/diffuse flags, and texture masks for stages that never sample t[s].
inline Nv2aFFPSKey nv2a_canonicalize_ff_ps_key(const Nv2aFFPSKey& in) {
    Nv2aFFPSKey out{};
    out.alpha_test_enable = in.alpha_test_enable ? 1u : 0u;
    out.alpha_func = out.alpha_test_enable ? in.alpha_func : 0u;
    out.fog_enable = in.fog_enable ? 1u : 0u;
    out.lighting_enable = 0u;
    out.has_diffuse = 0u;
    out.has_specular = in.has_specular ? 1u : 0u;

    uint8_t used_tex_mask = 0u;
    for (int s = 0; s < 4; ++s) {
        uint32_t cop = in.stage_color_op[s];
        if (cop <= 1u) break; // generate_ff_ps stops at the first disabled stage
        uint32_t ca1 = (cop == 3u) ? 0u : (in.stage_color_arg1[s] & 0x3Fu);
        uint32_t ca2 = (cop == 2u) ? 0u : (in.stage_color_arg2[s] & 0x3Fu);
        out.stage_color_op[s]   = cop;
        out.stage_color_arg1[s] = ca1;
        out.stage_color_arg2[s] = ca2;

        bool uses_tex = false;
        if (cop != 3u && (ca1 & 0x0Fu) == 2u) uses_tex = true;
        if (cop != 2u && (ca2 & 0x0Fu) == 2u) uses_tex = true;
        if (cop == 15u) uses_tex = true; // BLENDTEXTUREALPHA

        uint32_t aop = in.stage_alpha_op[s];
        if (aop > 1u) {
            uint32_t aa1 = (aop == 3u) ? 0u : (in.stage_alpha_arg1[s] & 0x3Fu);
            uint32_t aa2 = (aop == 2u) ? 0u : (in.stage_alpha_arg2[s] & 0x3Fu);
            out.stage_alpha_op[s]   = aop;
            out.stage_alpha_arg1[s] = aa1;
            out.stage_alpha_arg2[s] = aa2;
            if (aop != 3u && (aa1 & 0x0Fu) == 2u) uses_tex = true;
            if (aop != 2u && (aa2 & 0x0Fu) == 2u) uses_tex = true;
            if (aop == 15u) uses_tex = true;
        }
        if (uses_tex) used_tex_mask |= static_cast<uint8_t>(1u << s);
    }

    out.tex_bound_mask = static_cast<uint8_t>(in.tex_bound_mask & used_tex_mask);
    out.tex_is_volume_mask = static_cast<uint8_t>(in.tex_is_volume_mask & out.tex_bound_mask);
    out.tex_is_cube_mask = static_cast<uint8_t>((in.tex_is_cube_mask & out.tex_bound_mask) & ~out.tex_is_volume_mask);
    return out;
}

inline uint64_t nv2a_hash_ff_ps_key(const Nv2aFFPSKey& raw) {
    Nv2aFFPSKey c = nv2a_canonicalize_ff_ps_key(raw);
    auto mix_u32 = [](uint64_t& h, uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            h ^= static_cast<uint8_t>((v >> (i * 8)) & 0xFFu);
            h *= 0x100000001b3ull;
        }
    };
    auto mix_u8 = [](uint64_t& h, uint8_t v) {
        h ^= v;
        h *= 0x100000001b3ull;
    };
    uint64_t h = 0x46465056ull; // field-by-field hash, zero struct-padding dependence
    for (int s = 0; s < 4; ++s) {
        mix_u32(h, c.stage_color_op[s]);
        mix_u32(h, c.stage_color_arg1[s]);
        mix_u32(h, c.stage_color_arg2[s]);
        mix_u32(h, c.stage_alpha_op[s]);
        mix_u32(h, c.stage_alpha_arg1[s]);
        mix_u32(h, c.stage_alpha_arg2[s]);
    }
    mix_u8(h, c.tex_bound_mask);
    mix_u8(h, c.tex_is_cube_mask);
    mix_u8(h, c.tex_is_volume_mask);
    mix_u8(h, c.alpha_test_enable);
    mix_u8(h, c.alpha_func);
    mix_u8(h, c.fog_enable);
    mix_u8(h, c.has_specular);
    return h;
}

void nv2a_shaders_init(void* dx_dev_or_null, bool opengl_mode, const std::string& cache_dir);
void nv2a_shaders_shutdown();

Nv2aVertexDecl nv2a_parse_declaration(uint32_t decl_va);
Nv2aVertexDecl nv2a_decl_from_fvf(uint32_t fvf);
uint32_t nv2a_fvf_stride(uint32_t fvf);

const Nv2aCompiledVS* nv2a_get_xvu_vs(const Nv2aVertexDecl& decl, const uint8_t* xvu_bytes, size_t byte_len);
const Nv2aCompiledVS* nv2a_get_ff_vs(const Nv2aVertexDecl& decl);
const Nv2aCompiledPS* nv2a_get_xpu_ps(const uint32_t psdef_words[60], uint8_t vol_mask = 0, uint8_t cube_mask = 0);
const Nv2aCompiledPS* nv2a_get_ff_ps(const Nv2aFFPSKey& cfg);
