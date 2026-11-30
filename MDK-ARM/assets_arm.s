; Bitmap font and lookup tables linked directly into internal Flash.

                AREA    FONT_DATA, DATA, READONLY, ALIGN=2
                EXPORT  _binary_assets_font24_afnt_start
                EXPORT  _binary_assets_font24_afnt_end
_binary_assets_font24_afnt_start
                INCBIN  "..\assets\font24.afnt"
_binary_assets_font24_afnt_end

                AREA    UNICODE_MAP, DATA, READONLY, ALIGN=2
                EXPORT  _binary_assets_unicode_to_glyph_bin_start
                EXPORT  _binary_assets_unicode_to_glyph_bin_end
_binary_assets_unicode_to_glyph_bin_start
                INCBIN  "..\assets\unicode_to_glyph.bin"
_binary_assets_unicode_to_glyph_bin_end

                AREA    GB_MAP, DATA, READONLY, ALIGN=2
                EXPORT  _binary_assets_gb2312_to_glyph_bin_start
                EXPORT  _binary_assets_gb2312_to_glyph_bin_end
_binary_assets_gb2312_to_glyph_bin_start
                INCBIN  "..\assets\gb2312_to_glyph.bin"
_binary_assets_gb2312_to_glyph_bin_end

                END
