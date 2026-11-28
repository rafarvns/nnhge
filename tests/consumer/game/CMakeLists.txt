# The consumer game (spec 032 FR-6, FR-16): nnh_add_game() called from a nested folder of a game project, with every
# keyword it accepts. assets/ holds one asset of each kind the build converts (an image, a Tiled map and its tileset, an
# Aseprite export, a data file of DATA_SCHEMA's type, a font over a TTF, two string files, a glTF model, a sound), copied
# from the engine's test fixtures (tests/data/).
# Also the keyword half of the frozen 1.x compatibility check (spec 034 FR-12, tests/compat/v1/README.md): from v1.0.0
# every later 1.x must accept this call unchanged (a deprecated keyword may warn); change it only in a major.
nnh_add_game(nnh_consumer
    SOURCES src/main.cpp src/check_scene.cpp src/self_check.cpp
    ASSETS assets
    IMAGES images/logo.png
    DATA_SCHEMA src/data_types.cpp
    LANGUAGES en pt-BR
    BASE en
    STRICT_STRINGS
    TITLE "NNHGE Consumer"
    DESCRIPTION "A game project outside the engine"
    AUTHOR "NNHGE contributors"
    VERSION 1.2.3
    ICON package/icon.png
    CIA UNIQUE_ID 0xF7032 PRODUCT_CODE CTR-N-NNHC BANNER package/banner.png BANNER_AUDIO package/banner.wav)
