#!/usr/bin/env bash
# Run in the MSYS2 UCRT64 shell; stage a native, self-contained Windows folder.
set -euo pipefail
stage="$1"
mkdir -p "$stage/bin" "$stage/lib" "$stage/share"
cp "$MINGW_PREFIX/bin/libpud.dll" "$MINGW_PREFIX/bin/libwar2.dll" "$stage/bin/"
# A native Windows GUI launcher creates the real editor with CREATE_NO_WINDOW.
gcc -std=c11 -O2 -municode -mwindows -static-libgcc scripts/windows-launcher.c -o "$stage/War2Edit.exe"
objdump -p "$stage/War2Edit.exe" | grep -E 'Subsystem[[:space:]]+00000002[[:space:]]+\(Windows GUI\)'
efl_pkg=mingw-w64-ucrt-x86_64-efl
while IFS= read -r file; do
  [[ -f "$file" ]] || continue
  rel="${file#"$MINGW_PREFIX/"}"
  case "$rel" in
    bin/efreetd.exe|lib/ecore_con/*.exe|lib/efreet/*.exe|lib/ecore_evas/*.dll|lib/edje/*.dll|lib/elementary/*.dll|lib/evas/*.dll|share/elementary/*|share/efreet/*|share/ecore*/*|share/edje/*|share/evas/*|share/icons/*|share/mime/*|share/licenses/*)
      mkdir -p "$stage/$(dirname "$rel")"
      cp "$file" "$stage/$rel"
      ;;
  esac
done < <(pacman -Qlq "$efl_pkg")
for dir in etc/fonts share/fonts share/fontconfig share/mime; do
  if [[ -d "$MINGW_PREFIX/$dir" ]]; then
    mkdir -p "$stage/$(dirname "$dir")"
    cp -rL "$MINGW_PREFIX/$dir" "$stage/$(dirname "$dir")/"
  fi
done
# Resolve the PE import closure for the editor, dynamic EFL modules, plug-ins
# and helpers. Unlike ldd this does not depend on the running process' PATH.
declare -a queue=()
declare -A seen=()
while IFS= read -r -d '' file; do queue+=("$file"); done < <(find "$stage" -type f \( -iname '*.dll' -o -iname '*.exe' \) -print0)
for ((i=0; i<${#queue[@]}; i++)); do
  file="${queue[i]}"
  while IFS= read -r dll; do
    dll="${dll//$'\r'/}"
    key="${dll,,}"
    [[ -z "${seen[$key]+x}" ]] || continue
    seen[$key]=1
    if [[ -f "$stage/bin/$dll" ]]; then
      continue
    elif [[ -f "$MINGW_PREFIX/bin/$dll" ]]; then
      cp "$MINGW_PREFIX/bin/$dll" "$stage/bin/"
      queue+=("$stage/bin/$dll")
      pkg=$(pacman -Qoq "$MINGW_PREFIX/bin/$dll" 2>/dev/null || true)
      if [[ -n "$pkg" && -d "$MINGW_PREFIX/share/licenses/${pkg#mingw-w64-ucrt-x86_64-}" ]]; then
        mkdir -p "$stage/share/licenses"
        cp -r "$MINGW_PREFIX/share/licenses/${pkg#mingw-w64-ucrt-x86_64-}" "$stage/share/licenses/"
      fi
    elif [[ "$key" == api-ms-win-* || "$key" == ext-ms-win-* || -f "$(cygpath -u "$WINDIR")/System32/$dll" ]]; then
      continue
    else
      echo "Missing runtime dependency: $dll (required by $file)" >&2
      exit 1
    fi
  done < <(objdump -p "$file" | sed -n 's/^[[:space:]]*DLL Name: //p')
done
# Some EFL loaders derive module paths from the DLL location; on Windows
# the DLLs live in bin, not lib. Include both layouts for relocation.
for dir in ecore_evas evas edje; do
  if [[ -d "$stage/lib/$dir" ]]; then cp -r "$stage/lib/$dir" "$stage/bin/"; fi
done
cp COPYING "$stage/COPYING"
cat > "$stage/README.txt" <<'README'
War2Edit for Windows x64
Extract the entire folder and double-click War2Edit.exe.
No MSYS2 installation is required. Keep bin, lib and share together.
README
