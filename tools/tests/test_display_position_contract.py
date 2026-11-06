from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


def read(relative: str) -> str:
    return (ROOT / relative).read_text(encoding="utf-8")


def test_location_record_is_additive_and_fixed_size():
    protocol = read("firmware/common/display/mot_display_ble_protocol.h")
    assert "kLocationV1Feature = 1U << 13" in protocol
    assert "struct LocationV1" in protocol
    assert "static_assert(sizeof(LocationV1) == 20" in protocol
    assert "latitudeMicrodegrees" in protocol
    assert "longitudeMicrodegrees" in protocol


def test_adapter_and_client_use_separate_location_characteristic():
    adapter = read("firmware/esp32-c6/src/c6_display_ble.cpp")
    client = read("firmware/mot-display-c6/src/mot_ble_client.cpp")
    assert "kLocationUuid" in adapter
    assert "kLocationV1Feature" in adapter
    assert "kLocationUuid" in client
    assert "motBleClientLatestLocation" in client


def test_all_maintained_displays_offer_position_page():
    sources = (
        "firmware/mot-display-c6/src/main.cpp",
        "firmware/mot-display-c6/src/main_s3_185c.cpp",
        "firmware/mot-display-c6/src/main_s3_dualeye_128.cpp",
        "firmware/mot-display-c6/src/main_s3_long.cpp",
    )
    for source in sources:
        text = read(source)
        assert "POSITION" in text
        assert "motBleClientLatestLocation" in text
