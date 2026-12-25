#!/usr/bin/env python3
"""Finds the @c... tokens of the style sheets and the svg templates that nothing defines (QtQSSReader draws them red).

    python StylesModule/check_tokens.py [another.qss ...]

Sources of the tokens: the variables of aispaces_dark.qss / aispaces_light.qss (each file is checked with its own set) and the
theme tokens of WidgetsThemeManager (@cTheme.*, @cAppearance.*: their names are read from the code, themes are not calculated).
Exit code 1 - there are unknown tokens. The files given in the arguments (WPSClient/res/appearance/appearance.qss) are resolved
by the application itself (WPSCThemeCatalog): only their theme tokens are checked."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
MANAGER = ROOT.parent / "WidgetsModule" / "Managers" / "widgetsthememanager.cpp"
TOKEN = re.compile(r"@c[\w.]+")


def read(path):
    return path.read_text(encoding="utf-8-sig")


def theme_tokens():
    code = read(MANAGER)
    theme = set(re.findall(r'\b\w*[sS]et\w*\(\s*(?:QStringLiteral\()?"(\w+)"', code))
    theme |= set(re.findall(r'ThemeTokenPrefix \+ QStringLiteral\("(\w+)"', code))
    # for(const auto step : { 4, 5, ... }) { result.insert(QStringLiteral("accentA%1").arg(step), ...
    for steps, body in re.findall(r"for\(const auto step : \{([^}]*)\}\) \{(.*?)\n    \}", code, re.S):
        for name in re.findall(r'QStringLiteral\("(\w+)%1"\)', body):
            theme |= {name + step.strip() for step in steps.split(",")}
    appearance = set(re.findall(r'AppearanceTokenPrefix \+ QStringLiteral\("(\w+)"', code))
    for name in re.findall(r'setPx\(QStringLiteral\("(\w+)"', code):
        appearance |= {name, name + "N"}
    return {"@cTheme." + n for n in theme} | {"@cAppearance." + n for n in appearance}


def unknown(path, known, only_theme=False):
    result = []
    # the comments keep their lines
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), read(path), flags=re.S)
    for number, line in enumerate(text.splitlines(), 1):
        for token in TOKEN.findall(line):
            if only_theme and not token.startswith(("@cTheme.", "@cAppearance.")):
                continue
            if token not in known:
                result.append(f"{path}:{number}: {token}")
    return result


def main():
    theme = theme_tokens()
    problems = []
    for main_file in (ROOT / "aispaces_dark.qss", ROOT / "aispaces_light.qss"):
        text = read(main_file)
        known = theme | set(re.findall(r"(@c[\w.]+):[^;]+", text))
        files = [main_file] + [ROOT / name for name in re.findall(r'@import url\("([^)]*)"\);', text)]
        for folder in re.findall(r"@resource[\w.]*:([^;]+)", text):
            directory = ROOT / folder.strip().lstrip(":/")
            files += sorted(p for p in directory.glob("*") if p.is_file() and p.suffix in (".svg", ".qss", ".html"))
        for file in files:
            if not file.exists():
                problems.append(f"{main_file.name}: no file {file}")
                continue
            problems += [f"[{main_file.stem}] {p}" for p in unknown(file, known)]
    for extra in sys.argv[1:]:
        problems += unknown(Path(extra), theme, only_theme=True)
    print("\n".join(problems) if problems else "All the tokens of the style sheets are known.")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
