# Add our executable after upstream targets exist, without editing upstream.
cmake_language(EVAL CODE "cmake_language(DEFER CALL include \"${CMAKE_CURRENT_LIST_DIR}/CMakeLists.txt\")")
