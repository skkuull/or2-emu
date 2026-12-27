dependencies = {
	basePath = "./deps"
}

function dependencies.load()
	local dir = path.join(dependencies.basePath, "premake/*.lua")
	local deps = os.matchfiles(dir)

	for _, dep in pairs(deps) do
		dep = dep:gsub(".lua", "")
		require(dep)
	end
end

function dependencies.imports()
	for i, proj in pairs(dependencies) do
		if type(i) == "number" then
			proj.import()
		end
	end
end

function dependencies.projects()
	for i, proj in pairs(dependencies) do
		if type(i) == "number" then
			proj.project()
		end
	end
end

dependencies.load()

workspace "or2-emu"
	startproject "or2-emu"
	location "./build"
	objdir "%{wks.location}/obj"
	targetdir "%{wks.location}/bin/%{cfg.platform}/%{cfg.buildcfg}"

	configurations { "debug", "release" }

	language "C++"
	cppdialect "C++20"

	if os.istarget("windows") then
		platforms { "x64" }
	else
		platforms { "amd64", "arm64" }
	end

	filter "platforms:x64 or amd64"
		architecture "x86_64"
	filter "platforms:arm64"
		architecture "ARM64"
	filter {}

	symbols "On"
	staticruntime "On"
	editandcontinue "Off"
	warnings "Extra"
	characterset "ASCII"
	flags { "MultiProcessorCompile" }

	filter "system:windows"
		systemversion "latest"
		defines { "_WINDOWS", "WIN32", "_CRT_SECURE_NO_WARNINGS", "NOMINMAX" }
	filter { "system:linux or macosx" }
		buildoptions "-pthread"
		linkoptions "-pthread"
	filter {}

	filter "configurations:release"
		optimize "Size"
		defines "NDEBUG"
	filter "configurations:debug"
		optimize "Debug"
		defines { "DEBUG", "_DEBUG" }
	filter {}

project "or2-emu"
	kind "ConsoleApp"
	language "C++"

	pchheader "std_include.hpp"
	pchsource "src/std_include.cpp"

	files { "./src/**.hpp", "./src/**.cpp" }
	includedirs { "./src", "%{prj.location}/src" }

	filter "system:windows"
		links { "ws2_32" }
	filter {}

	dependencies.imports()

group "dependencies"
	dependencies.projects()
