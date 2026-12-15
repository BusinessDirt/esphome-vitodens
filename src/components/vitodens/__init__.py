"""Load the P300 controller shared by the package and water heater."""

import re

import esphome.codegen as cg
import esphome.config_validation as cv

DEPENDENCIES = ["usb_uart"]


def validate_language(value):
    value = cv.string_strict(value)
    if not re.fullmatch(r"[a-z]{2,3}(?:-[A-Z]{2})?", value):
        raise cv.Invalid("Expected a Vitodens language code such as de or pt-BR")
    return value


CONFIG_SCHEMA = cv.Schema({cv.Required("language"): validate_language})


async def to_code(config):
    # Apply the same selection to package lambdas and the controller translation unit.
    macro = config["language"].upper().replace("-", "_")
    cg.add_define(f"VITO_LANG_{macro}")
