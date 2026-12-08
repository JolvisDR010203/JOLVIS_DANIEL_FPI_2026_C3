# Makefile SISTEMA DE GESTION DE BIBLIOTECA v1.0 (fases F0-F7)
#
# Uso rapido (PowerShell, con mingw32-make en PATH):
#   mingw32-make
#   mingw32-make test
#   mingw32-make clean
#
# En Windows con el GCC de Code::Blocks:
#   $env:Path += ";C:\Program Files (x86)\CodeBlocks\MinGW\bin"
#   mingw32-make

CC      ?= gcc
ifeq ($(origin CC),default)
CC      := gcc
endif
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -O2 -g -Iinclude
LDFLAGS ?=

ifeq ($(OS),Windows_NT)
EXE   := .exe
RUN    = $(subst /,\,$1)
CLEAN := -del /Q /F
CLEAN_FILES = $(subst /,\,$(BIN) $(OBJ) $(TEST_BINS))
else
EXE   :=
RUN    = ./$1
CLEAN := -rm -f
CLEAN_FILES = $(BIN) $(OBJ) $(TEST_BINS)
endif

BIN       := biblioteca$(EXE)
SRC       := src/main.c src/util.c src/error.c src/consola.c src/fecha.c src/json.c src/json_escritor.c src/json_parser.c src/validacion.c src/libro.c src/estudiante.c src/empleado.c src/prestamo.c src/app.c src/app_acciones.c src/app_formularios.c src/formulario.c src/persistencia.c src/persistencia_carga.c src/persistencia_invariantes.c src/entrada.c src/tui.c src/pantallas.c
OBJ       := $(SRC:.c=.o)
TEST_BINS := tests/test_fecha$(EXE) tests/test_json$(EXE) tests/test_libro$(EXE) tests/test_prestamo$(EXE) tests/test_persistencia$(EXE) tests/test_tui$(EXE) tests/test_app$(EXE) tests/test_memoria$(EXE)
TEST_LIBS := $(filter-out src/main.c,$(SRC))
HDR       := $(wildcard include/*.h)

.PHONY: all test clean

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDFLAGS)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TEST_BINS)
	@$(call RUN,tests/test_fecha$(EXE))
	@$(call RUN,tests/test_json$(EXE))
	@$(call RUN,tests/test_libro$(EXE))
	@$(call RUN,tests/test_prestamo$(EXE))
	@$(call RUN,tests/test_persistencia$(EXE))
	@$(call RUN,tests/test_tui$(EXE))
	@$(call RUN,tests/test_app$(EXE))
	@$(call RUN,tests/test_memoria$(EXE))

tests/%$(EXE): tests/%.c $(TEST_LIBS) $(HDR)
	$(CC) $(CFLAGS) -o $@ $< $(TEST_LIBS)

clean:
	$(CLEAN) $(CLEAN_FILES)
