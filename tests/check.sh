#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python tests/holiday.py
python tests/alerts.py
python scripts/translate.py
git diff --exit-code -- src/packages/vitodens-en.yaml src/home-assistant/dashboard-en.jinja
python tests/dashboard.py
python tests/dashboard.py en
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
for test in replay control heat gas analysis program electricity; do
  g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all "tests/$test.cpp" src/components/vitodens/vitodens.cpp -o "$tmp/$test"
  "$tmp/$test"
done

# Exercise both Git loaders before a tag exists, without using a developer's secrets.
version="$(cat VERSION)"
[[ "$version" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
grep -Fxq "  vitodens_version: $version" docs/examples/esp32-s3.yaml
mkdir -p "$tmp/fixture/src"
cp -R src/components src/packages "$tmp/fixture/src/"
git -C "$tmp/fixture" init -q
git -C "$tmp/fixture" add src/components src/packages
git -C "$tmp/fixture" -c user.name=CI -c user.email=ci@example.invalid commit -qm fixture
git -C "$tmp/fixture" tag "$version"
sed 's|^  vitodens_root: .*|  vitodens_root: "src/"|' docs/examples/esp32-s3.yaml > "$tmp/device.yaml"
printf 'wifi_ssid: test-only\nwifi_password: "%s"\nvitodens_api_key: "%s"\n' "$(openssl rand -hex 16)" "$(openssl rand -base64 32)" > "$tmp/secrets.yaml"
export GIT_CONFIG_COUNT=2 GIT_CONFIG_KEY_0="url.file://$tmp/fixture.insteadOf" GIT_CONFIG_VALUE_0=https://github.com/BusinessDirt/esphome-vitodens
export GIT_CONFIG_KEY_1=protocol.file.allow GIT_CONFIG_VALUE_1=always
esphome config "$tmp/device.yaml" >/dev/null
sed "s@packages/vitodens.yaml@packages/vitodens-en.yaml@" "$tmp/device.yaml" > "$tmp/english.yaml"
esphome config "$tmp/english.yaml" >/dev/null
esphome compile "$tmp/device.yaml"
esphome compile "$tmp/english.yaml"
