# Doc generation lives in its own meson project so manpages can be built in
# isolation from the emilua build (and its asciidoctor/ruby toolchain). For
# instance, packagers can landlock the whole doc build:
#
#   cd doc
#   setpriv --landlock-rule path-beneath:write-file:. meson setup build
#   ninja -C build
#
# The actual generation rules are shared with the top-level project (which
# embeds this same directory through doc/gen/meson.build) in gen/meson.build.
project(
    'emilua-doc',
    meson_version : '>=1.3.0',
    license : 'BSL-1.0 OR MIT',
    # Keep in sync with the version in the top-level meson.build.
    version : '0.12.4',
)

fs = import('fs')

emilua_doc_version = meson.project_version() + get_option('version_suffix')
doc_root = meson.project_source_root()

subdir('gen')
