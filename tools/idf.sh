#!/bin/sh
# Activates the ESP-IDF environment and calls idf.py with the given arguments.
#   tools/idf.sh build
#   tools/idf.sh -p /dev/ttyACM1 flash
# An environment that is already active is used as it is. Otherwise the newest 5.5 release installed with the Espressif Installation Manager is activated.
# The activation script must be sourced and checks that through $0, so the call goes through sh -c.
cd "$(dirname "$0")/.." || exit 1
exec sh -c '
  activate() { . "$1" >/dev/null 2>&1; }
  if [ -z "$IDF_PATH" ] || [ -z "$IDF_PYTHON_ENV_PATH" ]; then
    script=
    for f in "$HOME"/.espressif/tools/activate_idf_v5.5*.sh; do
      [ -f "$f" ] && script=$f
    done
    if [ -z "$script" ]; then
      echo "ESP-IDF 5.5 nicht gefunden. Entweder mit dem Espressif Installation Manager installieren oder vorher die Umgebung der eigenen Installation aktivieren (im Ordner des IDF: . ./export.sh)." >&2
      exit 1
    fi
    activate "$script"
  fi
  exec "$IDF_PYTHON_ENV_PATH/bin/python" "$IDF_PATH/tools/idf.py" "$@"
' sh "$@"
