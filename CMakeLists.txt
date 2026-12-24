cmake_minimum_required(VERSION 3.22)

# macOS : binaire universel (Apple Silicon + Intel)
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "" FORCE)   # std::filesystem (NAM Core)
endif()

project(WigaAmpire VERSION 1.5.0)

option(AMPIRE_TOOLS "Build the Linux render / test tools" OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
# Compilation locale hors ligne : dependances fournies dans _deps (aucun telechargement)
if(NOT DEFINED JUCE_LOCAL_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/_deps/JUCE/CMakeLists.txt")
  set(JUCE_LOCAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/_deps/JUCE")
endif()
if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_NAMCORE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/_deps/NeuralAmpModelerCore/NAM")
  set(FETCHCONTENT_SOURCE_DIR_NAMCORE "${CMAKE_CURRENT_SOURCE_DIR}/_deps/NeuralAmpModelerCore")
endif()
if(DEFINED JUCE_LOCAL_DIR)
  add_subdirectory(${JUCE_LOCAL_DIR} juce)
else()
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------- NeuralAmpModelerCore (MIT) + Eigen + AudioDSPTools
# Sous-modules inclus (Eigen, AudioDSPTools). Hors ligne : -DFETCHCONTENT_SOURCE_DIR_NAMCORE=<clone local>
FetchContent_Declare(NamCore
  GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
  GIT_TAG a17870c3b0dfc0a3a49dc053d6f34d6bd2e7a018      # core 0.7.0 (crochet A2 nam::a2::set_factory), meme commit que le plugin TONE3000 0.0.14
  GIT_SHALLOW OFF                     # commit precis : pas de clone superficiel
  GIT_SUBMODULES_RECURSE ON
  SOURCE_SUBDIR "sources-only")       # aucun CMakeLists a cet endroit : sources seulement, outils NAM non construits
FetchContent_MakeAvailable(NamCore)

file(GLOB NAM_SOURCES "${namcore_SOURCE_DIR}/NAM/*.cpp" "${namcore_SOURCE_DIR}/NAM/*/*.cpp" "${namcore_SOURCE_DIR}/NAM/*/*/*.cpp")
# fichiers du core qui portent le meme nom (wavenet/model.cpp et standard/a2/model.cpp) : Xcode ne sait pas
# les compiler dans une meme bibliotheque OBJET (« model.o » introuvable a l'edition de liens). Chacun est donc
# compile par un petit fichier au nom unique qui l'inclut (meme code, objets distincts).
set(NAM_BASENAMES "")
foreach(src IN LISTS NAM_SOURCES)
  get_filename_component(base "${src}" NAME)
  list(APPEND NAM_BASENAMES "${base}")
endforeach()
set(NAM_UNIQUE_SOURCES "")
foreach(src IN LISTS NAM_SOURCES)
  get_filename_component(base "${src}" NAME)
  set(same ${NAM_BASENAMES})
  list(FILTER same INCLUDE REGEX "^${base}$")
  list(LENGTH same count)
  if(count GREATER 1)
    get_filename_component(dir "${src}" DIRECTORY)
    file(RELATIVE_PATH rel "${namcore_SOURCE_DIR}/NAM" "${dir}")
    string(REPLACE "/" "_" tag "${rel}")
    set(wrap "${CMAKE_CURRENT_BINARY_DIR}/nam_unique/nam_${tag}_${base}")
    file(WRITE "${wrap}.in" "#include \"${src}\"\n")
    configure_file("${wrap}.in" "${wrap}" COPYONLY)
    list(APPEND NAM_UNIQUE_SOURCES "${wrap}")
  else()
    list(APPEND NAM_UNIQUE_SOURCES "${src}")
  endif()
endforeach()
set(NAM_SOURCES ${NAM_UNIQUE_SOURCES})

# ---------------------------------------------------------------- NAM A2 Engine (TONE3000, MIT)
# Moteur C SIMD des captures A2 (A2-Full 8 canaux, A2-Lite 3 canaux), le meme que le plugin TONE3000 0.0.14 :
# AVX2 + FMA, AVX ou SSE2 choisi a l'execution sur x86-64, NEON sur Apple Silicon ; environ 6 fois plus rapide
# que le chemin A2 de NeuralAmpModelerCore. Enregistre comme implementation A2 du core (NamA2Install.cpp).
set(NAM_A2_ENGINE "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/nam-a2-engine")
list(APPEND NAM_SOURCES
  ${NAM_A2_ENGINE}/engines/simd/a2lite/nam_a2lite.c
  ${NAM_A2_ENGINE}/engines/simd/a2full/nam_a2full.c
  ${NAM_A2_ENGINE}/adapters/nam-core/a2_engine_dsp.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/NamA2Install.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/ParametricA2.cpp)          # captures parametriques .pnam (reglage continu)
# bibliotheque OBJET : tous les fichiers sont lies (les architectures s'enregistrent par objets statiques)
# en-tetes et definitions NAM (sans les objets) : pour le code partage du plugin
add_library(AmpireNamHeaders INTERFACE)
target_include_directories(AmpireNamHeaders INTERFACE
  ${namcore_SOURCE_DIR}
  ${namcore_SOURCE_DIR}/NAM
  ${namcore_SOURCE_DIR}/Dependencies/eigen
  ${namcore_SOURCE_DIR}/Dependencies/nlohmann
  ${namcore_SOURCE_DIR}/Dependencies/AudioDSPTools
  ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(AmpireNamHeaders INTERFACE NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
if(MSVC)
  target_compile_definitions(AmpireNamHeaders INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
endif()
add_library(AmpireNam OBJECT ${NAM_SOURCES})
target_link_libraries(AmpireNam PUBLIC AmpireNamHeaders)
target_include_directories(AmpireNam PRIVATE
  ${NAM_A2_ENGINE}/engines/simd/a2lite
  ${NAM_A2_ENGINE}/engines/simd/a2full
  ${NAM_A2_ENGINE}/adapters/nam-core)
set_target_properties(AmpireNam PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(AmpireNam PRIVATE /bigobj /W0 "$<$<CONFIG:Release>:/O2>")
else()
  target_compile_options(AmpireNam PRIVATE -w "$<$<CONFIG:Release>:-O3>")
endif()

# polices Inter (SIL OFL) et logo NINE HANDS | DSP integres au plugin
juce_add_binary_data(AmpireAssets SOURCES
  assets/Inter-SemiBold.otf
  assets/Inter-Bold.otf
  assets/Inter-Medium.otf
  assets/bg.png
  assets/knob_body.png
  assets/knob_shine.png
  assets/knob_mark.png
  assets/button.png
  assets/button_shadow.png
  assets/Orbitron-Bold.ttf
  assets/Orbitron-Regular.ttf
  assets/Poppins-Regular.ttf
  assets/Poppins-Medium.ttf
  assets/Poppins-Bold.ttf
  assets/t3k/T3K_logo.svg
  assets/t3k/TONE3000_logo.svg
  assets/mixform/mf_panel_bg.jpg
  assets/mixform/mf_knob_shadow.png assets/mixform/mf_knob_base.png assets/mixform/mf_knob_crown.png
  assets/mixform/mf_knob_marker.png assets/mixform/mf_knob_highlight.png
  assets/mixform/mf_fader_cap.png assets/mixform/mf_toggle_strip.png
  assets/mixform/mf_clip_off.png assets/mixform/mf_clip_on.png assets/mixform/mf_on_off.png assets/mixform/mf_on_on.png)

if(APPLE)
  set(AMPIRE_FORMATS VST3 AU)
else()
  set(AMPIRE_FORMATS VST3)
endif()

juce_add_plugin(Ampire
  COMPANY_NAME "Nine Hands DSP"
  BUNDLE_ID com.ninehandsdsp.ampire
  PLUGIN_MANUFACTURER_CODE Wiga          # code 4 lettres conserve (ne jamais changer)
  PLUGIN_CODE WgAm
  FORMATS ${AMPIRE_FORMATS}
  AU_MAIN_TYPE kAudioUnitType_Effect
  VST3_CATEGORIES Fx Distortion
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  PRODUCT_NAME "Ampire"
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Ampire PRIVATE
  PluginProcessor.cpp
  PluginEditor.cpp
  NamEngine.cpp
  CaptureLibrary.cpp
  Tone3000.cpp)


# verrou de taille de la fenetre du DAW (jamais sous 60 %, jamais au-dela de 150 %)
if(APPLE)
  target_sources(Ampire PRIVATE WindowMinSize.mm)
  target_link_libraries(Ampire PRIVATE "-framework Cocoa")
else()
  target_sources(Ampire PRIVATE WindowMinSize.cpp)
endif()
if(WIN32)
  target_link_libraries(Ampire PRIVATE comctl32 user32)
endif()
# mode stack (NhdStack.h) : interface VST3 de REAPER (funknown.h du SDK VST3 fourni avec JUCE)
target_include_directories(Ampire PRIVATE
  ${JUCE_SOURCE_DIR}/modules/juce_audio_processors_headless/format_types/VST3_SDK)

target_compile_definitions(Ampire PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Ampire
  PRIVATE
    AmpireNamHeaders
    AmpireAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_cryptography
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

# Les architectures NAM (SlimmableContainer, LSTM, ConvNet, Linear, Sequential...) s'enregistrent par objets
# statiques que rien ne reference. Places dans la bibliotheque statique partagee, l'editeur de liens les jetterait
# ("No config parser registered for architecture") : les objets NAM sont donc lies directement dans chaque format.
foreach(fmt IN LISTS AMPIRE_FORMATS)
  target_link_libraries(Ampire_${fmt} PRIVATE AmpireNam)
endforeach()

if(AMPIRE_TOOLS)
  add_subdirectory(tools)
endif()
