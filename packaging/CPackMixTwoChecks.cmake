# AI-generated (Claude Code). Start of AI-generated text.
# Mix Two: checks of the staged package files (CPACK_PRE_BUILD_SCRIPTS). CPack
# runs this file after it installed the files into its staging folder and
# before it makes the package.

# No fdk-aac in a Mix Two package (owner ruling). Mix Two still loads an
# fdk-aac library that the user installed himself (EncoderFdkAac).
# Note: the FFmpeg of the Windows build environment (avcodec-61.dll) imports
# fdk-aac.dll, so the DLL cannot simply be left out of a Windows package:
# FFmpeg would then fail to load. This check stops the package instead.
file(
  GLOB_RECURSE MIXTWO_FDK_AAC_FILES
  LIST_DIRECTORIES false
  "${CPACK_TEMPORARY_INSTALL_DIRECTORY}/*fdk-aac*"
  "${CPACK_TEMPORARY_INSTALL_DIRECTORY}/*fdk_aac*"
  "${CPACK_TEMPORARY_INSTALL_DIRECTORY}/*fdkaac*"
)
if(MIXTWO_FDK_AAC_FILES)
  list(JOIN MIXTWO_FDK_AAC_FILES "\n  " MIXTWO_FDK_AAC_LIST)
  message(
    FATAL_ERROR
    "Mix Two: this package would contain fdk-aac, which a Mix Two package must "
    "not contain:\n  ${MIXTWO_FDK_AAC_LIST}\n"
    "On Windows the FFmpeg of the build environment needs fdk-aac.dll. Use a "
    "build environment with an FFmpeg that is built without fdk-aac."
  )
endif()
# End of AI-generated text.
