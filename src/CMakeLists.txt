# Simulation core. Dependency direction (each may use only those before it):
#   core -> math -> collision -> physics -> platform -> render -> app
# The sim libraries never see GLFW/GL include paths, so a GL include there fails to compile.
add_subdirectory(core)
add_subdirectory(math)
add_subdirectory(physics)
