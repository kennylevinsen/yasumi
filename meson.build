project('yasumi', 'c',
	version: '0.1.0',
	license: 'MIT',
	default_options: [
		'c_std=c11',
		'warning_level=2',
	],
)

add_project_arguments(
	'-D_POSIX_C_SOURCE=200809L',
	language: 'c',
)

wayland_client = dependency('wayland-client')
wayland_server = dependency('wayland-server')

subdir('protocol')

executable('yasumi',
	'main.c',
	dependencies: [wayland_client, wayland_server, client_protos],
	install: true,
)
