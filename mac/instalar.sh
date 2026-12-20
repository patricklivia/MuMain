#!/bin/bash
# MU Eminence para Mac (teste): instala e atualiza. Rodar de novo baixa so o que mudou.
# Tudo fica em "~/MU Eminence"; para desinstalar, basta apagar essa pasta.
set -euo pipefail

REPO="https://github.com/patricklivia/MuMain/releases/download"
JOGO="${MU_PASTA:-$HOME/MU Eminence}"
SERVIDOR="179.199.147.193"
PORTA="44406"

erro() { echo; echo "ERRO: $*" >&2; exit 1; }

[ "$(uname -s)" = "Darwin" ] || erro "este instalador e so para Mac."
[ "$(sysctl -n hw.optional.arm64 2>/dev/null || echo 0)" = "1" ] ||
  erro "este Mac tem processador Intel. A versao de teste so roda em Mac com chip Apple (M1 ou mais novo)."
MACOS="$(sw_vers -productVersion | cut -d. -f1)"
if [ "$MACOS" -ge 26 ]; then VERSAO=26
elif [ "$MACOS" -ge 15 ]; then VERSAO=15
else erro "e preciso o macOS 15 ou mais novo (este e o $(sw_vers -productVersion)). Atualize em Ajustes > Geral."; fi

mkdir -p "$JOGO/.baixados"
cd "$JOGO"

tamanho() { curl -fsSLI "$1" | tr -d '\r' | awk 'tolower($1)=="content-length:"{n=$2} END{print n}'; }

# pacote <nome> <endereco>: baixa (continuando de onde parou) e junta em Data/ e fonts/
pacote() {
  local nome="$1" url="$2" marca=".baixados/$1.ok" zip=".baixados/$1.zip" tmp=".baixados/$1.tmp" novo rc esperado veio
  novo="$(tamanho "$url")" || novo=""
  [ -n "$novo" ] || erro "nao consegui acessar $url"
  if [ -f "$marca" ] && [ "$(cat "$marca")" = "$novo" ]; then echo "$nome: ja esta atualizado."; return; fi
  echo "Baixando $nome ($((novo / 1048576)) MB)..."
  # sobra de outra versao do arquivo nao pode ser continuada
  if [ -f "$zip" ] && [ "$(cat "$zip.tam" 2>/dev/null)" != "$novo" ]; then rm -f "$zip"; fi
  echo "$novo" > "$zip.tam"
  if [ "$(stat -f%z "$zip" 2>/dev/null || echo 0)" != "$novo" ]; then
    curl -fL --progress-bar --retry 5 -C - -o "$zip" "$url"
  fi
  echo "Instalando $nome..."
  rm -rf "$tmp"; mkdir -p "$tmp"
  # tar, e nao unzip: o pacote e feito no Windows e tem nomes com acento que o unzip nao consegue criar no Mac
  rc=0; LC_ALL=en_US.UTF-8 /usr/bin/tar -xf "$zip" --options 'zip:hdrcharset=CP437' -C "$tmp" 2>"$tmp.erros" || rc=$?
  esperado="$(/usr/bin/unzip -Z1 "$zip" | LC_ALL=C grep -vc '[/\\]$' || true)"
  veio="$(find "$tmp" -type f | LC_ALL=C grep -c '' || true)"
  echo "$nome: $veio de $esperado arquivos"
  if [ "$rc" -ne 0 ] || [ "$veio" -lt "$esperado" ]; then head -5 "$tmp.erros"; fi
  # nomes que so mudam em maiusculas viram um arquivo so no Mac; mais falta que isso e defeito
  [ "$veio" -gt 0 ] && [ "$((esperado - veio))" -le 100 ] || erro "o pacote $nome veio com defeito. Rode o instalador de novo."
  rm -f "$tmp.erros"
  if [ -d "$tmp/Data" ]; then ditto "$tmp" "$JOGO"; else mkdir -p Data; ditto "$tmp" "$JOGO/Data"; fi
  rm -rf "$tmp" "$zip" "$zip.tam"
  echo "$novo" > "$marca"
}

pacote base     "$REPO/android-dados/MU-Eminence-Data.zip"
pacote eminence "https://www.mueminence.com.br/mobile/Data.zip"
pacote sons     "$REPO/eminence-sons/Sons.zip"

echo "Baixando o jogo..."
curl -fL --progress-bar -o .baixados/app.tar.gz "${MU_APP_URL:-$REPO/mac-teste/MU-Eminence-Mac-$VERSAO.tar.gz}"
rm -rf .baixados/app; mkdir .baixados/app
tar -xzf .baixados/app.tar.gz -C .baixados/app
ditto .baixados/app/Data "$JOGO/Data"   # telas iguais as deste jogo
rm -rf "MU Eminence.app"
mv ".baixados/app/MU Eminence.app" .
rm -rf .baixados/app .baixados/app.tar.gz

# O jogo le Data, fonts e config.ini ao lado do programa; ficam fora dele para sobreviver as atualizacoes.
DENTRO="MU Eminence.app/Contents/MacOS"
[ -f config.ini ] || cp config.ini.template config.ini
sed -i '' -e "s/^ServerIP=.*/ServerIP=$SERVIDOR/" -e "s/^ServerPort=.*/ServerPort=$PORTA/" \
  -e 's/^Locale=en$/Locale=pt/' config.ini
for item in Data fonts config.ini; do
  rm -rf "${DENTRO:?}/$item"
  ln -s "../../../$item" "$DENTRO/$item"
done

# O video procura os shaders em Resources, e a compilacao deixa eles ao lado do programa.
[ -e "MU Eminence.app/Contents/Resources/shaders" ] ||
  ln -s ../MacOS/shaders "MU Eminence.app/Contents/Resources/shaders"

echo
echo "Pronto! O jogo esta em: $JOGO/MU Eminence.app"
[ -n "${MU_NAO_ABRIR:-}" ] || open "MU Eminence.app"
