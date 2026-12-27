libtommath = {
	source = path.join(dependencies.basePath, "libtommath"),
}

function libtommath.import()
	links { "libtommath" }
	libtommath.includes()
end

function libtommath.includes()
	includedirs { libtommath.source }

	defines { "LTM_DESC" }

	filter "system:windows"
		defines { "MP_NO_DEV_URANDOM" }
	filter {}
end

function libtommath.project()
	project "libtommath"
		kind "StaticLib"
		language "C"
		warnings "Off"

		libtommath.includes()

		files { path.join(libtommath.source, "*.c") }
		defines { "_LIB" }
end

table.insert(dependencies, libtommath)
