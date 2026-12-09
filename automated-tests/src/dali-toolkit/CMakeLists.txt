SET(PKG_NAME "dali-toolkit")

SET(EXEC_NAME "tct-${PKG_NAME}-core")
SET(RPM_NAME "core-${PKG_NAME}-tests")

SET(CAPI_LIB "dali-toolkit")

# List of test case sources (Only these get parsed for test cases)
SET(TC_SOURCES
  utc-Dali-AnimatedImageVisual.cpp
  utc-Dali-AnimatedVectorImageVisual.cpp
  utc-Dali-ArcVisual.cpp
  utc-Dali-RenderEffect.cpp
  utc-Dali-Builder.cpp
  utc-Dali-CanvasView.cpp
  utc-Dali-CheckBoxButton.cpp
  utc-Dali-ConfirmationPopup.cpp
  utc-Dali-Constexpr.cpp
  utc-Dali-FadeTransition.cpp
  utc-Dali-FlexContainer.cpp
  utc-Dali-FlexNode.cpp
  utc-Dali-GaussianBlurView.cpp
  utc-Dali-GpuMemoryProfile.cpp
  utc-Dali-ImageUrlUtils.cpp
  utc-Dali-ImageView.cpp
  utc-Dali-ImageVisual.cpp
  utc-Dali-ImageUrl.cpp
  utc-Dali-JsonParser.cpp
  utc-Dali-KeyInputFocusManager.cpp
  utc-Dali-ParticleSystem.cpp
  utc-Dali-PropertyBridge.cpp
  utc-Dali-ScrollBar.cpp
  utc-Dali-ScrollView.cpp
  utc-Dali-RulerOwnership.cpp
  utc-Dali-ShaderEffects.cpp
  utc-Dali-ScaleTransition.cpp
  utc-Dali-SlideTransition.cpp
  utc-Dali-TableView.cpp
  utc-Dali-Text-BaseSpan.cpp
  utc-Dali-Text-ForegroundColorSpan.cpp
  utc-Dali-Text-CharacterSpacingSpan.cpp
  utc-Dali-Text-FontSpan.cpp
  utc-Dali-Text-BoldSpan.cpp
  utc-Dali-Text-ICU.cpp
  utc-Dali-Text-ItalicSpan.cpp
  utc-Dali-Text-BackgroundColorSpan.cpp
  utc-Dali-Text-Range.cpp
  utc-Dali-Text-SpannableString.cpp
  utc-Dali-Text-UnderlineSpan.cpp
  utc-Dali-Text-StrikethroughSpan.cpp
  utc-Dali-TextEditor.cpp
  utc-Dali-TextField.cpp
  utc-Dali-TextGeometry.cpp
  utc-Dali-TextLabel.cpp
  utc-Dali-TextLabel-Async.cpp
  utc-Dali-TextSelectionPopup.cpp
  utc-Dali-TextSelectionPopupMirroringLTR.cpp
  utc-Dali-TextSelectionPopupMirroringRTL.cpp
  utc-Dali-TextureManager.cpp
  utc-Dali-Tooltip.cpp
  utc-Dali-Transition.cpp
  utc-Dali-TransitionData.cpp
  utc-Dali-Button.cpp
  utc-Dali-CameraView.cpp
  utc-Dali-Control.cpp
  utc-Dali-ControlImpl.cpp
  utc-Dali-ControlRenderers.cpp
  utc-Dali-ItemLayout.cpp
  utc-Dali-ItemView.cpp
  utc-Dali-KeyboardFocusManager.cpp
  utc-Dali-Popup.cpp
  utc-Dali-PushButton.cpp
  utc-Dali-RadioButton.cpp
  utc-Dali-ToggleButton.cpp
  utc-Dali-ScrollViewEffect.cpp
  utc-Dali-SvgVisual.cpp
  utc-Dali-Toolkit.cpp
  utc-Dali-ToolkitPreInitialize.cpp
  utc-Dali-Visual.cpp
  utc-Dali-VisualCacheHitDetach.cpp
  utc-Dali-VisualFactory.cpp
  utc-Dali-MediaView.cpp
  utc-Dali-VideoView.cpp
  utc-Dali-WebView.cpp
  utc-Dali-AsyncImageLoader.cpp
  utc-Dali-SyncImageLoader.cpp
  utc-Dali-ControlWrapper.cpp
  utc-Dali-DragAndDropDetector.cpp
  utc-Dali-NPatchUtilities.cpp
  utc-Dali-GlView.cpp
  utc-Dali-GlViewDirectRendering.cpp
)

# List of test harness files (Won't get parsed for test cases)
SET(TEST_HARNESS_SOURCES
  dali-toolkit-test-utils/toolkit-adaptor.cpp
  dali-toolkit-test-utils/toolkit-async-task-manager.cpp
  dali-toolkit-test-utils/toolkit-ui-context.cpp
  dali-toolkit-test-utils/toolkit-canvas-renderer.cpp
  dali-toolkit-test-utils/toolkit-clipboard.cpp
  dali-toolkit-test-utils/toolkit-direct-rendering-egl.cpp
  dali-toolkit-test-utils/toolkit-event-thread-callback.cpp
  dali-toolkit-test-utils/toolkit-environment-variable.cpp
  dali-toolkit-test-utils/toolkit-icu.cpp
  dali-toolkit-test-utils/toolkit-input-method-context.cpp
  dali-toolkit-test-utils/toolkit-input-method-options.cpp
  dali-toolkit-test-utils/toolkit-lifecycle-controller.cpp
  dali-toolkit-test-utils/toolkit-native-image.cpp
  dali-toolkit-test-utils/toolkit-native-image-queue.cpp
  dali-toolkit-test-utils/toolkit-physical-keyboard.cpp
  dali-toolkit-test-utils/toolkit-style-monitor.cpp
  dali-toolkit-test-utils/toolkit-test-application.cpp
  dali-toolkit-test-utils/toolkit-test-font-client.cpp
  dali-toolkit-test-utils/toolkit-texture-upload-manager.cpp
  dali-toolkit-test-utils/toolkit-timer.cpp
  dali-toolkit-test-utils/toolkit-trigger-event-factory.cpp
  dali-toolkit-test-utils/toolkit-tts-player.cpp
  dali-toolkit-test-utils/toolkit-vector-animation-renderer.cpp
  dali-toolkit-test-utils/toolkit-vector-image-renderer.cpp
  dali-toolkit-test-utils/toolkit-video-player.cpp
  dali-toolkit-test-utils/toolkit-web-engine.cpp
  dali-toolkit-test-utils/toolkit-window.cpp
  dali-toolkit-test-utils/toolkit-scene-holder.cpp
  dali-toolkit-test-utils/dali-test-suite-utils.cpp
  dali-toolkit-test-utils/dali-toolkit-test-suite-utils.cpp
  dali-toolkit-test-utils/dummy-control.cpp
  dali-toolkit-test-utils/mesh-builder.cpp
  dali-toolkit-test-utils/test-actor-utils.cpp
  dali-toolkit-test-utils/test-addon-manager.cpp
  dali-toolkit-test-utils/test-animation-data.cpp
  dali-toolkit-test-utils/test-application.cpp
  dali-toolkit-test-utils/test-button.cpp
  dali-toolkit-test-utils/test-encoded-image-buffer.cpp
  dali-toolkit-test-utils/test-harness.cpp
  dali-toolkit-test-utils/test-gesture-generator.cpp
  dali-toolkit-test-utils/test-gl-abstraction.cpp
  dali-toolkit-test-utils/test-graphics-sync-impl.cpp
  dali-toolkit-test-utils/test-graphics-sync-object.cpp
  dali-toolkit-test-utils/test-graphics-buffer.cpp
  dali-toolkit-test-utils/test-graphics-command-buffer.cpp
  dali-toolkit-test-utils/test-graphics-controller.cpp
  dali-toolkit-test-utils/test-graphics-framebuffer.cpp
  dali-toolkit-test-utils/test-graphics-texture.cpp
  dali-toolkit-test-utils/test-graphics-pipeline.cpp
  dali-toolkit-test-utils/test-graphics-program.cpp
  dali-toolkit-test-utils/test-graphics-reflection.cpp
  dali-toolkit-test-utils/test-graphics-sampler.cpp
  dali-toolkit-test-utils/test-graphics-shader.cpp
  dali-toolkit-test-utils/test-platform-abstraction.cpp
  dali-toolkit-test-utils/test-render-controller.cpp
  dali-toolkit-test-utils/test-render-surface.cpp
  dali-toolkit-test-utils/test-trace-call-stack.cpp
  dali-toolkit-test-utils/test-native-image.cpp
  test-text-geometry-utils.cpp
)

# Need to link directly with glesv2 and egl as we override some GL/EGL functions in toolkit-direct-rendering-egl.cpp
# As the GLES backend is dynamically loaded, if we don't link directly then the GLES backend uses the REAL function
# rather than the overloaded one in the test suite
PKG_CHECK_MODULES(${CAPI_LIB} REQUIRED
  dali3-core
  dali3-adaptor
  dali3-toolkit
  glesv2
  egl
)

ADD_COMPILE_OPTIONS( -O0 -ggdb --coverage -Wall -Werror -DDEBUG_ENABLED)
ADD_COMPILE_OPTIONS( ${${CAPI_LIB}_CFLAGS_OTHER} )

# Ignore some warning options
# TODO : Why it is not be ignored at root CMakeLists.txt?
INCLUDE(CheckCXXCompilerFlag)

CHECK_CXX_COMPILER_FLAG(-Wno-self-assign-overloaded HAVE_NO_SELF_ASSIGN_OVERLOADED)
IF (HAVE_NO_SELF_ASSIGN_OVERLOADED)
  ADD_COMPILE_OPTIONS( -Wno-self-assign-overloaded )
ENDIF()

CHECK_CXX_COMPILER_FLAG(-Wno-unused-const-variable HAVE_NO_UNUSED_CONST_VARIABLE)
IF(HAVE_NO_UNUSED_CONST_VARIABLE)
  ADD_COMPILE_OPTIONS( -Wno-unused-const-variable)
ENDIF()

ADD_DEFINITIONS(-DTEST_RESOURCE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/../../resources\" )

FOREACH(directory ${${CAPI_LIB}_LIBRARY_DIRS})
    SET(CMAKE_CXX_LINK_FLAGS "${CMAKE_CXX_LINK_FLAGS} -L${directory}")
ENDFOREACH(directory ${CAPI_LIB_LIBRARY_DIRS})

INCLUDE_DIRECTORIES(
  ../../../
  ${${CAPI_LIB}_INCLUDE_DIRS}
  dali-toolkit-test-utils
)

ADD_CUSTOM_COMMAND(
  COMMAND ${SCRIPT_DIR}/tcheadgen.sh ${EXEC_NAME}.h ${TC_SOURCES}
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  OUTPUT ${EXEC_NAME}.h
  COMMENT "Generating test tables"
  )

ADD_EXECUTABLE(${EXEC_NAME} ${EXEC_NAME}.h ${EXEC_NAME}.cpp ${TC_SOURCES} ${TEST_HARNESS_SOURCES})
TARGET_LINK_LIBRARIES(${EXEC_NAME}
    -Wl,--no-as-needed # Force linking to library even if linker thinks we don't need it, this ensures EGL libraries are loaded at test startup
    ${${CAPI_LIB}_LIBRARIES}
    -lpthread --coverage -ldl
)

INSTALL(PROGRAMS ${EXEC_NAME}
    DESTINATION ${BIN_DIR}/${EXEC_NAME}
)

# Host-only source plugin. Load by SONAME after the test opens this exact fixture.
ADD_LIBRARY(media-frame-source-test-plugin SHARED dali-toolkit-test-utils/test-media-frame-source-plugin.cpp)
SET_TARGET_PROPERTIES(media-frame-source-test-plugin PROPERTIES
    OUTPUT_NAME dali3-media-frame-source-plugin
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/media-frame-source)
TARGET_LINK_LIBRARIES(media-frame-source-test-plugin ${${CAPI_LIB}_LDFLAGS} --coverage)
ADD_DEPENDENCIES(${EXEC_NAME} media-frame-source-test-plugin)
TARGET_COMPILE_DEFINITIONS(${EXEC_NAME} PRIVATE
    TEST_MEDIA_FRAME_SOURCE_PLUGIN_PATH="$<TARGET_FILE:media-frame-source-test-plugin>")
