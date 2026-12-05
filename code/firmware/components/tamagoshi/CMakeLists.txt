idf_component_register(
    SRCS "tama_core.c"
         "tama_msg.c"
         "tama_codec.c"
         "tama_store.c"
         "tama_ble.c"
         "tamagoshi_app.cpp"
         "pet_asset.c"
         "divorce_asset.c"
         "marry_asset.c"
         "fight_asset.c"
         "icons/app_icon_tamagoshi.c"
    INCLUDE_DIRS "include" "icons"
    REQUIRES lvgl esp_brookesia nvs_flash bt esp_wifi esp_netif esp_timer
             esp_driver_i2s espressif__esp_codec_dev
             waveshare__esp32_s3_touch_amoled_2_06
)

# L'icone et le GIF sont generes : voir tools/tama_icon.py et tools/pet_gif.py.
# Pour changer de compagnon : remplacer pet.gif puis relancer pet_gif.py.

# Autotest : lance « Marier » seul, six secondes apres le demarrage, pour
# reproduire un plantage avec le journal branche. Desactive par defaut ; il ne
# sert qu'a la mise au point (idf.py -DTAMA_SELFTEST=ON -B build-autotest flash).
option(TAMA_SELFTEST "Autotest du mariage au demarrage" OFF)
if(TAMA_SELFTEST)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TAMA_SELFTEST)
endif()

# Tests du coeur, executes sur la montre au demarrage (la machine de
# developpement n'a plus de compilateur hote). Meme fichier que sur
# l'ordinateur : test/test_core.c. Desactive par defaut.
option(TAMA_CORETEST "Execute les tests du coeur au demarrage" OFF)
if(TAMA_CORETEST)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TAMA_CORETEST)
    target_sources(${COMPONENT_LIB} PRIVATE "test/test_core.c" "test/coretest.c")
    # Le fichier de tests definit main() : on le renomme pour ne pas entrer en
    # collision avec celui de l'application.
    set_source_files_properties("test/test_core.c"
        PROPERTIES COMPILE_DEFINITIONS "main=tama_test_main")
endif()

# Banc des bebes : marie la montre a un partenaire fictif, pose quatre bebes
# et arme une naissance a 70 s. Sert aux captures d'ecran de la collection
# (-DTAMA_DEMO_BABY=ON, avec XZ_BABYSNAP cote main). Jamais dans un binaire
# livre : il ecrit un faux couple dans la memoire.
option(TAMA_DEMO_BABY "Banc : collection de bebes de demonstration" OFF)
if(TAMA_DEMO_BABY)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TAMA_DEMO_BABY)
endif()
