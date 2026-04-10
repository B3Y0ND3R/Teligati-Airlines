import re

filename = 'airport.cpp'
with open(filename, 'r', encoding='utf-8') as f:
    text = f.read()

pattern = re.compile(
    r'drawCubeColored\(shader,\s*([A-Za-z0-9_]+),\s*(.*?),\s*(.*?),\s*(.*?),\s*0,\s*0,\s*0,\s*(.*?),\s*(.*?),\s*(.*?),\s*(glass|cGlass|glsSec|railGlass),\s*.*?,\s*.*?,\s*.*?\);',
    re.DOTALL
)

def repl(match):
    matrix = match.group(1)
    px = match.group(2)
    py = match.group(3)
    pz = match.group(4)
    sx = match.group(5)
    sy = match.group(6)
    sz = match.group(7)
    col = match.group(8)
    spaces = ' ' * 31
    return f'drawGlassPanel(shader, {matrix}, {px}, {py}, {pz}, 0,0,0,\n{spaces}{sx}, {sy}, {sz}, texHeliBody, {col}, 0.35f);'

new_text, count = pattern.subn(repl, text)
print(f'Replaced {count} instances of drawCubeColored.')

with open(filename, 'w', encoding='utf-8') as f:
    f.write(new_text)
