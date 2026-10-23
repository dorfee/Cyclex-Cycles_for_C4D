# Keep the original symbols available to the running crash-report handler.
# Applied only to our plugin target; SDK frameworks and source are unchanged.
cmake_language(DEFER CALL set_target_properties plugin PROPERTIES
  PDB_NAME "plugin-parameterfix" PDB_NAME_RELEASE "plugin-parameterfix")
