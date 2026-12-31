#!/usr/bin/env python3
"""Files that become part of the program: embed.py OUT [cave|worker|app FOLDER]. Written only when they changed."""
import json, pathlib, re, subprocess, sys
root = pathlib.Path(__file__).resolve().parent.parent; out = pathlib.Path(sys.argv[1]); what = sys.argv[2] if len(sys.argv) > 2 else ''
def put(name, text):
    p = out/name
    if not p.exists() or p.read_text() != text: p.write_text(text)
def numbers(b): return ',\n'.join(','.join(map(str, b[i:i+40])) for i in range(0, len(b), 40))
if what == 'cave':
    code = (out/'cave.bin').read_bytes(); at = {}
    for l in subprocess.check_output(['nm', str(out/'cave.elf')], text=True).splitlines():
        p = l.split()
        if len(p) == 3 and p[2].startswith('sp_'): at[p[2]] = int(p[0], 16)
    assert len(at) == 4 and len(code) < 0x4000
    put('cave_embed.h', ''.join(f'#define CAVE_{k.upper()} 0x{v:x}u\n' for k, v in at.items())+'static const unsigned char cave_bin[] = {'+numbers(code)+'};\n')
    js = (root/'card/js/card.js').read_bytes()+b'\0'; room = int(re.search(r'#define SCRIPT_CAP (0x[0-9a-f]+)u', (root/'card/hook.c').read_text()).group(1), 16); assert len(js) < room
    put('script_embed.h', 'static const unsigned char card_js[] = {'+numbers(js)+'};\n')
elif what == 'app':                                   # the app under Games, whole. param.json last: it is what makes the folder an app
    import zlib
    def pack(p, i): z = out/f'file{i}.z'; z.write_bytes(zlib.compress(p.read_bytes(), 9)); return z.resolve()
    folder = (root/sys.argv[3]).resolve(); files = sorted((p for p in folder.rglob('*') if p.is_file() and (p.suffix in ('.bin', '.dds', '.prx', '.png', '.ttf', '.json'))), key=lambda p: (p.name == 'param.json', p.name == 'eboot.bin', str(p)))
    put('files.gen.S', '.section .rodata,"a"\n'+''.join(f'.balign 16\n.globl app_file_{i}\n.hidden app_file_{i}\napp_file_{i}: .incbin "{pack(p, i)}"\n' for i, p in enumerate(files))+'.section .note.GNU-stack,"",@progbits\n')
    put('files.gen.cpp', '#include "../../src/game.h"\nextern "C" { '+' '.join(f'extern const unsigned char app_file_{i}[] __attribute__((visibility("hidden")));' for i in range(len(files)))+' }\nnamespace music::game { const File kFiles[] = {\n'+''.join(f'{{ "{p.relative_to(folder)}", app_file_{i}, {p.stat().st_size}, {(out/f'file{i}.z').stat().st_size} }},\n' for i, p in enumerate(files))+f'}}; const int kFileCount = {len(files)}; }}\n')
elif what == 'worker':
    b = (out/'worker.elf').read_bytes(); put('worker_blob.c', '__attribute__((aligned(16))) const unsigned char worker_blob[] = {'+numbers(b)+f'}};\nconst unsigned int worker_blob_size = {len(b)};\n')
else:
    text = lambda name, space, b: f'#include <string>\nnamespace {space} {{ extern const std::string {name}; static const unsigned char data[] = {{{numbers(b)}}}; const std::string {name}(reinterpret_cast<const char *>(data), sizeof(data)); }}\n'
    page = (root/'web/index.html').read_text(); assert page.count('const T={};') == 1
    tongues = [(t, {'pt': 'pt-PT', 'pt-BR': 'pt', 'zh-Hans': 'zh-CN', 'zh-Hant': 'zh-TW'}.get(t, t)) for t in 'en da de es fr sv no ru it nl pt pt-BR fi pl cs hu ro tr el ja ko zh-Hans zh-Hant th vi id ar'.split()]; words = {t: json.loads((root/f'lang/{t}.json').read_text()) for t, _ in tongues}
    for t in words: assert words[t].keys() == words['en'].keys() and all(words[t].values()), f'lang/{t}.json lacks something'
    small = lambda j: json.dumps(j, ensure_ascii=False, separators=(',', ':'))
    put('words.gen.cpp', '#include "../../src/words.h"\nnamespace music::speak { const Tongue kTongues[] = {\n'+''.join(f'{{ "{t}", "{y}", R"~~~({small(words[t])})~~~" }},\n' for t, y in tongues)+f'}}; const int kCount = {len(tongues)}; }}\n')
    put('page.gen.cpp', text('kPage', 'music', page.replace('const T={};', 'const T='+small(words['en'])+';').encode())); put('icon.gen.cpp', text('icon', 'music::console', (root/'web/icon.png').read_bytes()))
    ca = (root/'vendor/veyamux/installer/cacert.pem').read_bytes(); put('ca.gen.c', 'extern const unsigned char kCertificates[]; extern const unsigned long kCertificatesSize;\nconst unsigned char kCertificates[] = {'+numbers(ca)+f'}};\nconst unsigned long kCertificatesSize = {len(ca)};\n')
