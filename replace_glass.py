import re

with open('airport.cpp', 'r') as f:
    code = f.read()

pattern = r"drawCubeColored\s*\(\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(.*?),\s*(glass|railGlass|glsSec|cGlass)\s*,\s*[^)]+\)"
replacement = r"drawCubeTextured(\1, \2, \3, \4, \5, \6, \7, \8, \9, \10, \11, texHeliBody, \12, 2, 32.0f, glm::vec2(1.0f), true, 0.35f, glm::vec2(0.0f))"

new_code, count = re.subn(pattern, replacement, code)
print(f"Replaced {count} instances of drawCubeColored directly matching glass types.")

# Special case for the glassPane lambda
lambda_pattern = r"(auto\s+glassPane\s*=\s*\[&\]\([^)]+\)\s*\{[\s\S]*?)drawCubeColored\s*\([^)]+glass\s*,\s*0\.1f\s*,\s*SH_GLASS\s*,\s*SP_GLASS\s*\);"
lambda_repl = r"\1drawCubeTextured(shader, I, faceX, gY, faceZ, 0, 0, 0, WT * 0.70f, wH, wW, texHeliBody, glass, 2, 32.0f, glm::vec2(1.0f), true, 0.35f, glm::vec2(0.0f));"
new_code, count2 = re.subn(lambda_pattern, lambda_repl, new_code)
print(f"Replaced {count2} instances of glassPane lambda draw call.")

with open('airport.cpp', 'w') as f:
    f.write(new_code)
