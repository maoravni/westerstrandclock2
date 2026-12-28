from aioesphomeapi.posix_tz import parse_posix_tz

from esphome import pins
import esphome.codegen as cg
from esphome.components import select, time
import esphome.config_validation as cv
from esphome.const import CONF_ID, ENTITY_CATEGORY_CONFIG
from esphome.helpers import cpp_string_escape

DEPENDENCIES = ["esp32", "time"]
AUTO_LOAD = ["select"]

CONF_IN1_PIN = "in1_pin"
CONF_IN2_PIN = "in2_pin"
CONF_TIMEZONES = "timezones"
CONF_DEFAULT_TIMEZONE = "default_timezone"
CONF_TIMEZONE_SELECT = "timezone_select"

ns = cg.esphome_ns.namespace("westerstrand_tc")
WesterstrandTC = ns.class_("WesterstrandTC", cg.Component)
TimeZoneSelect = ns.class_("TimeZoneSelect", select.Select)

DEFAULT_TIMEZONES = [
    "Asia/Jerusalem",
    "UTC",
    "Europe/London",
    "Europe/Lisbon",
    "Europe/Paris",
    "Europe/Berlin",
    "Europe/Stockholm",
    "Europe/Rome",
    "Europe/Madrid",
    "Europe/Amsterdam",
    "Europe/Athens",
    "Europe/Helsinki",
    "Europe/Kyiv",
    "Europe/Istanbul",
    "Europe/Moscow",
    "Africa/Cairo",
    "Africa/Johannesburg",
    "Asia/Dubai",
    "Asia/Kolkata",
    "Asia/Bangkok",
    "Asia/Singapore",
    "Asia/Shanghai",
    "Asia/Tokyo",
    "Asia/Seoul",
    "Australia/Perth",
    "Australia/Sydney",
    "Pacific/Auckland",
    "Pacific/Honolulu",
    "America/Anchorage",
    "America/Los_Angeles",
    "America/Phoenix",
    "America/Denver",
    "America/Chicago",
    "America/New_York",
    "America/Toronto",
    "America/Mexico_City",
    "America/Sao_Paulo",
    "America/Argentina/Buenos_Aires",
]


def _validate_zone(value):
    value = cv.string_strict(value)
    if not time.validate_tz(value):
        raise cv.Invalid("Time zone cannot be empty")
    return value


def _validate(config):
    zones = config[CONF_TIMEZONES]
    if len(set(zones)) != len(zones):
        raise cv.Invalid("Time zones must be unique", path=[CONF_TIMEZONES])
    default = config.setdefault(CONF_DEFAULT_TIMEZONE, zones[0])
    if default not in zones:
        raise cv.Invalid(
            f"'{default}' is not in the time zone list", path=[CONF_DEFAULT_TIMEZONE]
        )
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(WesterstrandTC),
            cv.Required(CONF_IN1_PIN): pins.internal_gpio_output_pin_schema,
            cv.Required(CONF_IN2_PIN): pins.internal_gpio_output_pin_schema,
            cv.Optional(CONF_TIMEZONES, default=DEFAULT_TIMEZONES): cv.All(
                cv.ensure_list(_validate_zone), cv.Length(min=1)
            ),
            cv.Optional(CONF_DEFAULT_TIMEZONE): cv.string_strict,
            cv.Optional(CONF_TIMEZONE_SELECT): select.select_schema(
                TimeZoneSelect,
                entity_category=ENTITY_CATEGORY_CONFIG,
                icon="mdi:map-clock",
            ),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    _validate,
)


def _rule(rule):
    return (
        f"{{{rule.time_seconds}, {rule.day}, time::DSTRuleType::{rule.type.name}, "
        f"{rule.month}, {rule.week}, {rule.day_of_week}}}"
    )


async def to_code(config):
    cg.add_define("USE_TIME_TIMEZONE")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await cg.add_pin(var.set_in1_pin, config[CONF_IN1_PIN])
    await cg.add_pin(var.set_in2_pin, config[CONF_IN2_PIN])

    zones = config[CONF_TIMEZONES]
    entries = []
    for zone in zones:
        tz = parse_posix_tz(time.validate_tz(zone))
        entries.append(
            f"{{{cpp_string_escape(zone)}, {{{tz.std_offset_seconds}, {tz.dst_offset_seconds}, "
            f"{_rule(tz.dst_start)}, {_rule(tz.dst_end)}}}}}"
        )
    table = f"{config[CONF_ID].id}_timezones"
    cg.add_global(
        cg.RawStatement(
            f"static const westerstrand_tc::TimeZone {table}[] = {{{', '.join(entries)}}};"
        )
    )
    cg.add(
        var.set_timezones(
            cg.RawExpression(table),
            len(zones),
            zones.index(config[CONF_DEFAULT_TIMEZONE]),
        )
    )

    if conf := config.get(CONF_TIMEZONE_SELECT):
        sel = await select.new_select(conf, options=zones, fixed_options=True)
        cg.add(sel.set_parent(var))
        cg.add(var.set_timezone_select(sel))
