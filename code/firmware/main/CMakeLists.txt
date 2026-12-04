idf_component_register(
    SRCS "main.cpp" "app_settings.cpp" "app_assistant.cpp" "app_music.cpp"
         "app_perplexe.cpp" "app_war.cpp" "app_fight.cpp"
         "xiaozhi_client.cpp"
         "icons/app_icon_settings.c" "icons/app_icon_assistant.c"
         "icons/app_icon_music.c" "icons/app_icon_perplexe.c"
         "icons/app_icon_guerre.c" "icons/app_icon_fight.c"
    INCLUDE_DIRS "." "../components/tamagoshi/include"
)

# Bancs d'ecran (XZ_AUTOTEST, XZ_BABYSNAP...) : ils ne sont pas actives par
# defaut. Pour une campagne de captures, ajouter temporairement ici
#   target_compile_definitions(${COMPONENT_LIB} PRIVATE
#       XZ_AUTOTEST=1 XZ_AUTOTEST_PAGE=6 XZ_POWERSNAP=1)
# avec -DTAMA_DEMO_BABY=ON cote composant, puis recompiler sans.
# Rien ici : l'image livree ne doit contenir aucun banc d'essai.

# NE PAS ajouter -O2 ici. Le projet est compile en -Og, ce qui coute de la
# marge au moteur audio, mais un -O2 sur ce composant a provoque un gel du
# systeme une seconde apres l'ouverture de l'app Musique (plus aucun journal,
# ni plantage ni watchdog). La marge s'obtient en reduisant le travail du
# moteur, pas par l'optimisation.


