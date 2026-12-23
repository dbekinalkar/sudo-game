from conan import ConanFile
from conan.tools.cmake import CMakeDeps, CMakeToolchain, cmake_layout


class SudoGame(ConanFile):
    settings = "os", "arch", "compiler", "build_type"

    def layout(self):
        cmake_layout(self, generator="Ninja")

    def build_requirements(self):
        if self.settings.os != "Emscripten":
            self.test_requires("catch2/3.8.1")

    def generate(self):
        CMakeDeps(self).generate()
        toolchain = CMakeToolchain(self, generator="Ninja")
        toolchain.presets_prefix = "wasm" if self.settings.os == "Emscripten" else "native"
        toolchain.generate()
