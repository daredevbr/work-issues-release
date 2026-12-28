add_library(wi_host STATIC
    Platform.cpp ClubWorld.cpp Journal.cpp Wardrobe.cpp Phone.cpp PhoneArt.cpp
    Controller.cpp Interactions.cpp Activities.cpp PhonePage.cpp Prompts.cpp
    Rest.cpp Meeting.cpp Appointment.cpp)
target_link_libraries(wi_host PUBLIC wi_client)
target_compile_options(wi_host PRIVATE /W4)

add_library(WorkIssues MODULE Script.cpp ../content/DanceFloor.cpp)
add_dependencies(WorkIssues vicehook_import)
target_link_libraries(WorkIssues PRIVATE wi_host "${IMPORT_LIB}" user32 kernel32)
target_compile_options(WorkIssues PRIVATE /W4)
# Rebuilding the corresponding sources must not generate a new identity
# solely because the linker ran at a different time.
target_link_options(WorkIssues PRIVATE "$<$<CONFIG:Release>:/Brepro>" "$<$<CONFIG:Release>:/INCREMENTAL:NO>")
set_target_properties(WorkIssues PROPERTIES PREFIX "" SUFFIX ".asi"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
