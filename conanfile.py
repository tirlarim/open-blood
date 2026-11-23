from conan import ConanFile
from conan.tools.cmake import CMakeDeps, CMakeToolchain


class Application(ConanFile):
    settings = "os", "arch", "compiler", "build_type"
    requires = ('fmt/12.1.0', 'abseil/20260107.1', 'types/2.0.0', 'traitify/4.0.0', 'random/2.0.0', 'logger/4.0.0', 'backtrace/2.0.0')

    def layout(self):
        self.folders.generators = "generators"

    def generate(self):
        CMakeDeps(self).generate()
        tc = CMakeToolchain(self)
        tc.user_presets_path = False
        tc.generate()
