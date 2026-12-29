CC = gcc
CFLAGS = -Wall -Wextra -std=gnu99 -g -Iinc
LDFLAGS = -lm -pthread -lrt

SRCDIR = src
OBJDIR = obj
BINDIR = bin

MASTER_SOURCES = \
	$(SRCDIR)/master.c \
	$(SRCDIR)/libs/paramsHandler.c \
	$(SRCDIR)/libs/shmCommon.c \
	$(SRCDIR)/libs/shmState.c \
	$(SRCDIR)/libs/shmSync.c \
	$(SRCDIR)/libs/gameLogic.c \
	$(SRCDIR)/libs/directions.c \
	$(SRCDIR)/libs/aiCatalog.c \
	$(SRCDIR)/libs/viewRender.c

VISTA_SOURCES = \
	$(SRCDIR)/vista.c \
	$(SRCDIR)/libs/shmCommon.c \
	$(SRCDIR)/libs/shmState.c \
	$(SRCDIR)/libs/shmSync.c \
	$(SRCDIR)/libs/scoreChart.c \
	$(SRCDIR)/libs/viewRender.c

# Común a todos los jugadores. Cada ejecutable le suma una IA de src/ai/.
JUGADOR_SOURCES = \
	$(SRCDIR)/jugador.c \
	$(SRCDIR)/libs/shmCommon.c \
	$(SRCDIR)/libs/shmState.c \
	$(SRCDIR)/libs/shmSync.c \
	$(SRCDIR)/libs/playerAI.c \
	$(SRCDIR)/libs/directions.c \
	$(SRCDIR)/libs/searchWindow.c

# bin/jugador es greedy; el resto se compila como bin/jugador_<ia>.
AIS = random lookahead astar territorial
AI_TARGETS = $(AIS:%=jugador_%)
AI_OBJS = $(patsubst %,$(OBJDIR)/ai/%.o,greedy $(AIS))

# El jugador humano reemplaza la IA por el teclado.
HUMANO_SOURCES = \
	$(JUGADOR_SOURCES) \
	$(SRCDIR)/humano.c \
	$(SRCDIR)/libs/keyboard.c \
	$(SRCDIR)/libs/viewRender.c

MENU_SOURCES = \
	$(SRCDIR)/menu.c \
	$(SRCDIR)/libs/menuState.c \
	$(SRCDIR)/libs/menuScreen.c \
	$(SRCDIR)/libs/keyboard.c \
	$(SRCDIR)/libs/aiCatalog.c \
	$(SRCDIR)/libs/viewRender.c

MASTER_OBJS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(MASTER_SOURCES))
VISTA_OBJS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(VISTA_SOURCES))
JUGADOR_OBJS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(JUGADOR_SOURCES))
HUMANO_OBJS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(HUMANO_SOURCES))
MENU_OBJS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(MENU_SOURCES))

MASTER_BIN = $(BINDIR)/master
VISTA_BIN = $(BINDIR)/vista
JUGADOR_BIN = $(BINDIR)/jugador
HUMANO_BIN = $(BINDIR)/jugador_humano
MENU_BIN = $(BINDIR)/menu

.PHONY: all master vista jugador menu jugador_humano $(AI_TARGETS) test compare clean
all: master vista jugador menu jugador_humano $(AI_TARGETS)

master: $(MASTER_OBJS)
	@mkdir -p $(BINDIR)
	$(CC) -o $(MASTER_BIN) $(MASTER_OBJS) $(LDFLAGS)

vista: $(VISTA_OBJS)
	@mkdir -p $(BINDIR)
	$(CC) -o $(VISTA_BIN) $(VISTA_OBJS) $(LDFLAGS)

jugador: $(JUGADOR_OBJS) $(OBJDIR)/ai/greedy.o
	@mkdir -p $(BINDIR)
	$(CC) -o $(JUGADOR_BIN) $^ $(LDFLAGS)

jugador_humano: $(HUMANO_OBJS)
	@mkdir -p $(BINDIR)
	$(CC) -o $(HUMANO_BIN) $(HUMANO_OBJS) $(LDFLAGS)

menu: $(MENU_OBJS)
	@mkdir -p $(BINDIR)
	$(CC) -o $(MENU_BIN) $(MENU_OBJS) $(LDFLAGS)

$(AI_TARGETS): jugador_%: $(JUGADOR_OBJS) $(OBJDIR)/ai/%.o
	@mkdir -p $(BINDIR)
	$(CC) -o $(BINDIR)/$@ $^ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

# Dependencias de headers generadas por gcc (-MMD).
-include $(patsubst %.o,%.d,$(sort $(MASTER_OBJS) $(VISTA_OBJS) $(JUGADOR_OBJS) $(AI_OBJS) $(HUMANO_OBJS) $(MENU_OBJS)))

test:
	@bash tests/run.sh

compare:
	@bash tests/compare.sh

clean:
	rm -rf $(OBJDIR) $(BINDIR)
