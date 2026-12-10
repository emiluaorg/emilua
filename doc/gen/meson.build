# Shared manpage generation rules. This file is not a meson project on its
# own. It is included either by doc/meson.build (standalone doc builds) or by
# the top-level meson.build (when -Denable_manpages=true). In both cases the
# including project must define first:
#
# * fs: the fs module (import('fs')).
# * emilua_doc_version: version (plus optional suffix) for mansource.
# * doc_root: the path to the doc/ directory in the source tree.

asciidoctor = find_program('asciidoctor', native : true)

asciidoctor_diagram_args = []

if run_command(
    asciidoctor, '--require=asciidoctor-diagram', '--backend=manpage',
    '--doctype=manpage', '--out-file=-',
    doc_root / 'modules' / 'tutorial' / 'pages' / 'getting-started.adoc',
    check : false
).returncode() == 0
    asciidoctor_diagram_args += [
        '--require=asciidoctor-diagram',
        '--attribute=plantuml-format=utxt',
        '--attribute=ditaa-format=txt',
    ]
endif

custom_target(
    'manpages',
    build_by_default : true,
    command : [
        asciidoctor,
        '--backend=manpage',
        '--attribute=VERSION=' + emilua_doc_version,
        '--out-file=@OUTPUT@',
        '@INPUT@',
    ],
    output : '@BASENAME@',
    input : doc_root / 'man' / 'emilua.1.adoc',
    install : true,
    install_dir : get_option('mandir') / 'man1',
    install_tag : 'man',
)

foreach line : fs.read(doc_root / 'modules' / 'ref' / 'all.adoc').split('\n')
    if not line.startswith('include::')
        continue
    endif
    input = (
        doc_root / 'modules' / 'ref' /
        line.replace('include::', '').replace('[]', ''))
    custom_target(
        fs.stem(input) + '.3em',
        build_by_default : true,
        command : [
            asciidoctor,
            '--backend=manpage',
            '--doctype=manpage',
            '--attribute=mansource=Emilua ' + emilua_doc_version,
            '--attribute=manmanual=Emilua reference',
            '--attribute=doctitle=@BASENAME@(3em)',
            asciidoctor_diagram_args,
            '--out-file=@OUTPUT@',
            '@INPUT@',
        ],
        output : '@BASENAME@.3em',
        input : input,
        install : true,
        install_dir : get_option('mandir') / 'man3em',
        install_tag : 'man',
    )
endforeach

foreach line : fs.read(doc_root / 'modules' / 'tutorial' / 'all.adoc').split('\n')
    if not line.startswith('include::')
        continue
    endif
    input = (
        doc_root / 'modules' / 'tutorial' /
        line.replace('include::', '').replace('[]', ''))
    custom_target(
        'emilua-' + fs.stem(input) + '.7',
        build_by_default : true,
        command : [
            asciidoctor,
            '--backend=manpage',
            '--doctype=manpage',
            '--attribute=mansource=Emilua ' + emilua_doc_version,
            '--attribute=manmanual=Emilua reference',
            '--attribute=doctitle=emilua-@BASENAME@(7)',
            asciidoctor_diagram_args,
            '--out-file=@OUTPUT@',
            '@INPUT@',
        ],
        output : 'emilua-@BASENAME@.7',
        input : input,
        install : true,
        install_dir : get_option('mandir') / 'man7',
        install_tag : 'man',
    )
endforeach
