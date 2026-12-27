libtomcrypt = {
	source = path.join(dependencies.basePath, "libtomcrypt"),
}

function libtomcrypt.import()
	links { "libtomcrypt" }
	libtomcrypt.includes()
end

function libtomcrypt.includes()
	includedirs { path.join(libtomcrypt.source, "src/headers") }

	defines {
		"LTC_NO_FAST",
		"LTC_NO_PROTOTYPES",
		"LTC_NO_FILE",
		"ARGTYPE=4",
	}
end

function libtomcrypt.project()
	project "libtomcrypt"
		kind "StaticLib"
		language "C"
		warnings "Off"

		libtomcrypt.includes()
		libtommath.import()

		files { path.join(libtomcrypt.source, "src/**.c") }

		removefiles {
			path.join(libtomcrypt.source, "src/**/*_test.c"),
			path.join(libtomcrypt.source, "src/**/*tab.c"),
		}

		defines {
			"_CRT_SECURE_NO_WARNINGS",
			"LTC_SOURCE",
			"_LIB",
			"USE_LTM",
			"LTC_NO_TEST",
		}
end

table.insert(dependencies, libtomcrypt)
