Import("env")

env.Append(CPPPATH=[env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV/lvgl")])

# LVGL ships ARM Helium and NEON assembly. The Xtensa assembler still parses
# those files, and their headers are not assembly. Drop them; the C fallback
# is what this target uses.
def _skip_foreign_asm(node):
    name = node.name if hasattr(node, "name") else ""
    if name in ("lv_blend_helium.S", "lv_blend_neon.S"):
        return None
    return node

env.AddBuildMiddleware(_skip_foreign_asm, "*.S")

env.BuildSources(
    "$BUILD_DIR/lifering_ui",
    "$PROJECT_DIR/../src",
    "+<*> -<main_sdl.c> -<port_sdl.c>",
)
