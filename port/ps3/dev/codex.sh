#!/bin/bash
# Codex goes through docs/ps3/TAREAS-CODEX.md, a session for each task, until none is left or one changes nothing (its usage ran out, or it failed).
#   bash port/ps3/dev/codex.sh [how many tasks at most]      what it says is left in port/build/codex
cd "$(dirname "${BASH_SOURCE[0]}")/../../.." || exit 1
LIST=docs/ps3/TAREAS-CODEX.md
mkdir -p port/build/codex
[ "$(git branch --show-current)" = ps3/codex ] || { echo "la rama no es ps3/codex"; exit 1; }
for ((i = 0; i < ${1:-9}; i++)); do
    task=$(grep -m1 '^## .*PENDIENTE' $LIST) || { echo "no quedan tareas"; exit 0; }
    out=port/build/codex/$(date +%m%d-%H%M)
    echo "$(date +%H:%M) $task"
    codex exec --approve-for-me -m gpt-6.2-sol -c model_reasoning_effort=medium -o "$out.txt" \
        "Sigue AGENTS.md. Haz solo esta tarea de $LIST: \"${task#\#\# }\". Usa los agentes que dice AGENTS.md, con sus pruebas y su revisión. Al terminar cambia PENDIENTE por HECHA, o por TRABADA con el motivo, anota el resultado en la lista y deja el commit. No empieces otra tarea." \
        < /dev/null > "$out.log" 2>&1
    rc=$?
    cat "$out.txt" 2>/dev/null
    if grep -qxF "$task" $LIST; then echo "rc=$rc: la tarea sigue pendiente"; tail -5 "$out.log" | cut -c1-300; exit 1; fi
done
