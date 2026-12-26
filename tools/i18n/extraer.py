#!/usr/bin/env python3
"""Los textos que lupdate no ve, a un .cpp que sí ve (solo para lupdate: no se compila).

lupdate lee C++ y QML. Lo demás se marca así y sale de acá:
  - la web (assets/web/<interfaz>/): `t("texto")` en el JS y, en el HTML,
    `data-i18n="texto"` (el contenido), `data-i18n-placeholder`, `data-i18n-title`,
    `data-i18n-aria-label`, `data-i18n-alt`. El contexto es `web/<interfaz>` (`web/comun` lo de todas).
  - la página propia de cada versión (versiones/<id>/web/), igual, con el contexto `web/evento`.
  - la página del tablero web (src/tablero-web/web: puente.js), con el contexto `web/control`.
  - en C++, una función corta del archivo que traduce lo que le pasan (`std::string T(const char* s)
    { return traducir("oficio", s); }`): sus llamadas `T("texto")`, con el contexto de la función.

Cada texto sale como QT_TRANSLATE_NOOP("<contexto>", "<texto>") (QT_TRANSLATE_N_NOOP si
lleva %n: es un plural), así entra al mismo .ts que el resto y la traducción se hace en un
solo lugar.

Uso: tools/i18n/extraer.py <salida.cpp>
"""
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
WEB = RAIZ / "assets" / "web"
TABLERO_WEB = RAIZ / "src" / "tablero-web" / "web"

# t("…") / t('…') que no sea parte de otro nombre (st(, x.t(, $t()
JS_T = re.compile(r"""(?<![\w.$])t\(\s*(["'])((?:\\.|(?!\1).)*?)\1""", re.S)
HTML_ATTR = re.compile(r"""data-i18n(?:-placeholder|-title|-aria-label|-alt)?\s*=\s*(["'])(.*?)\1""", re.S)


CPP_ATAJO = re.compile(r"""std::string (\w+)\(const char\s?\* ?(\w+)[^)]*\) *\{ *return [^;{]*?traducir\w*\("([^"]+)", \2\)""")
CPP_LITERAL = r'''"(?:\\.|[^"\\])*"(?:\s*"(?:\\.|[^"\\])*")*'''


def de_js(literal: str) -> str:
    """Un literal de JS (sin comillas) al texto que representa."""
    out, i = [], 0
    escapes = {"n": "\n", "t": "\t", "r": "\r", "\\": "\\", "'": "'", '"': '"', "`": "`"}
    while i < len(literal):
        c = literal[i]
        if c == "\\" and i + 1 < len(literal):
            n = literal[i + 1]
            if n == "u" and i + 5 < len(literal):
                out.append(chr(int(literal[i + 2 : i + 6], 16)))
                i += 6
                continue
            out.append(escapes.get(n, n))
            i += 2
            continue
        out.append(c)
        i += 1
    return "".join(out)


def a_cpp(texto: str) -> str:
    return '"' + texto.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\t", "\\t") + '"'


def de_html(attr: str) -> str:
    return (attr.replace("&quot;", '"').replace("&#39;", "'").replace("&lt;", "<").replace("&gt;", ">")
            .replace("&amp;", "&"))


def archivos_web():
    """(archivo, contexto): assets/web/<interfaz>/ con web/<interfaz>, la página propia de cada
    versión con web/evento (usa el mismo vivo.js), su página de operador con web/control y la página del tablero web (src/tablero-web/web: puente.js) con web/control, el contexto que usa al traducir."""
    for f in sorted(WEB.rglob("*")):
        yield f, f"web/{f.relative_to(WEB).parts[0]}" if f.is_file() else ""
    for f in sorted(RAIZ.glob("versiones/*/web/**/*")):
        yield f, "web/evento"
    for f in sorted(RAIZ.glob("versiones/*/control/**/*")):
        yield f, "web/control"
    for f in sorted(TABLERO_WEB.rglob("*")):
        yield f, "web/control"


def textos_web():
    for f, contexto in archivos_web():
        if f.suffix not in (".js", ".html", ".htm", ".mjs") or not f.is_file():
            continue
        if f == WEB / "comun" / "i18n.js":  # el traductor mismo: sus ejemplos no son textos
            continue
        texto = f.read_text(encoding="utf-8", errors="replace")
        if f.suffix in (".html", ".htm"):
            for m in HTML_ATTR.finditer(texto):
                if m.group(2):
                    yield contexto, de_html(m.group(2)), f
        for m in JS_T.finditer(texto):
            if m.group(2):
                yield contexto, de_js(m.group(2)), f


def textos_cpp():
    """Las llamadas a una función que traduce: lupdate no la conoce, o les pone el contexto de su espacio."""
    for f in sorted((RAIZ / "src").rglob("*.cpp")):
        if "tests" in f.relative_to(RAIZ).parts:
            continue
        texto = f.read_text(encoding="utf-8", errors="replace")
        for nombre, contexto in dict(m.group(1, 3) for m in CPP_ATAJO.finditer(texto)).items():
            # También las dos puntas de `T(a ? "una" : "otra")`.
            for m in re.finditer(rf"""(?<![\w.:>]){nombre}\(\s*(?:[^"();]*\?\s*)?({CPP_LITERAL})(?:\s*:\s*({CPP_LITERAL}))?""", texto):
                for literal in filter(None, m.groups()):
                    yield contexto, "".join(de_js(x[1:-1]) for x in re.findall(r'"(?:\\.|[^"\\])*"', literal)), f


def main() -> int:
    if len(sys.argv) > 1 and sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    lineas = ["// GENERADO por tools/i18n/extraer.py: lo lee lupdate, no se compila."]
    vistos = set()
    for contexto, texto, f in (*textos_web(), *textos_cpp()):
        if (contexto, texto) in vistos:
            continue
        vistos.add((contexto, texto))
        lineas.append(f"// {f.relative_to(RAIZ).as_posix()}")
        # Con %n es un plural: lupdate lo marca numerus con la variante _N_.
        macro = "QT_TRANSLATE_N_NOOP" if "%n" in texto else "QT_TRANSLATE_NOOP"
        lineas.append(f"{macro}({a_cpp(contexto)}, {a_cpp(texto)});")
    pathlib.Path(sys.argv[1]).write_text("\n".join(lineas) + "\n", encoding="utf-8")
    print(f"[i18n] {len(vistos)} textos de la web y de las funciones que traducen")
    return 0


if __name__ == "__main__":
    sys.exit(main())
