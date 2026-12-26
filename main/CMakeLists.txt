idf_component_register(
    SRCS "main.c" "app.c" "bt_audio.c" "console.c" "decoder.c" "fonts.c" "gfx.c" "lcd.c"
         "net.c" "radio.c" "settings.c" "stream.c" "ui_draw.c" "web.c"
         "I18n.c" "Strings_common.c" "Strings_menu.c" "Strings_radio.c" "Strings_setup.c" "Strings_web.c"
    INCLUDE_DIRS "."
    EMBED_TXTFILES "www/index.html")
