#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python scripts/translate.py check
python tests/translations.py
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
locales=()
for catalog in src/translations/*.json; do
  locale="$(basename "$catalog" .json)"
  if [[ -n "${1:-}" && "$locale" != "$1" ]]; then
    continue
  fi
  locales+=("$locale")
  python tests/holiday.py "$locale"
  python tests/alerts.py "$locale"
  for firmware in src/translations/*.json; do
    python tests/dashboard.py "$locale" "$(basename "$firmware" .json)"
  done
  macro="$(printf '%s' "$locale" | tr '[:lower:]' '[:upper:]' | tr '-' '_')"
  for test in replay control heat gas analysis program electricity; do
    g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all \
      "-DVITO_LANG_$macro" "tests/$test.cpp" src/components/vitodens/vitodens.cpp -o "$tmp/$test"
    "$tmp/$test"
  done
done

if [[ "${#locales[@]}" -eq 0 ]]; then
  echo "No matching language catalog" >&2
  exit 1
fi

# Exercise both Git loaders before a tag exists, without using a developer's secrets.
version="$(cat VERSION)"
[[ "$version" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
mkdir -p "$tmp/fixture/src"
cp -R src/components src/packages "$tmp/fixture/src/"
git -C "$tmp/fixture" init -q
git -C "$tmp/fixture" add src/components src/packages
git -C "$tmp/fixture" -c user.name=CI -c user.email=ci@example.invalid commit -qm fixture
git -C "$tmp/fixture" tag "$version"
sed "s/^  vitodens_ref: .*/  vitodens_ref: $version/" docs/examples/esp32-s3.yaml > "$tmp/device.yaml"
printf 'wifi_ssid: test-only\nwifi_password: "%s"\nvitodens_api_key: "%s"\n' "$(openssl rand -hex 16)" "$(openssl rand -base64 32)" > "$tmp/secrets.yaml"
export GIT_CONFIG_COUNT=2 GIT_CONFIG_KEY_0="url.file://$tmp/fixture.insteadOf" GIT_CONFIG_VALUE_0=https://github.com/BusinessDirt/esphome-vitodens
export GIT_CONFIG_KEY_1=protocol.file.allow GIT_CONFIG_VALUE_1=always
for locale in "${locales[@]}"; do
  sed "s/^  vitodens_language: .*/  vitodens_language: \"$locale\"/" "$tmp/device.yaml" > "$tmp/device-$locale.yaml"
  esphome config "$tmp/device-$locale.yaml" >/dev/null
  esphome compile "$tmp/device-$locale.yaml"
done
