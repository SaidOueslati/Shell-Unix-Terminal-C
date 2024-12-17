CC = gcc

CFLAGS = -Wall -Wextra -g -std=c99

LDFLAGS = -lreadline

SRCDIR = src
OBJDIR = obj

SRCS = main.c analyse.c executeur.c affiche.c externes.c internes.c
SRCS := $(addprefix $(SRCDIR)/, $(SRCS))
OBJS = $(patsubst $(SRCDIR)/%.c, $(OBJDIR)/%.o, $(SRCS))

TARGET = fsh

all: $(TARGET)

$(TARGET): $(OBJS)
	@echo "Lien des fichiers objets pour créer l'exécutable $(TARGET)"
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c
	@mkdir -p $(OBJDIR)
	@echo "Compilation de $< vers $@"
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@echo "Nettoyage des fichiers générés"
	rm -rf $(OBJDIR) $(TARGET)

.PHONY: all clean
