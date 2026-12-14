# Builds web_page.cpp from web/index.html: the page the DLL serves when web\index.html is not beside it.
import sys
src, dst = sys.argv[1], sys.argv[2]
data = open(src, 'rb').read().replace(b'\r\n', b'\n')
text = data.decode('utf-8')
chunks, cur, size = [], [], 0
for ch in text:   # MSVC limits one string literal (16 KB); pieces of at most 15000 bytes, cut between characters
    n = len(ch.encode('utf-8'))
    if size + n > 15000:
        chunks.append('R"FBPAGE(' + ''.join(cur) + ')FBPAGE"'); cur, size = [], 0
    cur.append(ch); size += n
if cur: chunks.append('R"FBPAGE(' + ''.join(cur) + ')FBPAGE"')
assert ')FBPAGE"' not in data.decode('utf-8')
out = ['// made by tools/embed.py from web/index.html: do not edit', '#include <string>', 'namespace fb {',
       'static const char* const kParts[] = {']
out += ['    ' + c + ',' for c in chunks]
out += ['};', 'const char* BuiltInPage() {', '    static const std::string page = [] {',
        '        std::string s; for (const char* p : kParts) s += p; return s;', '    }();',
        '    return page.c_str();', '}', '}  // namespace fb', '']
open(dst, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
print(f'{dst}: {len(data)} bytes of page in {len(chunks)} pieces')
