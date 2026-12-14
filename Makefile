# **************************************************************************** #
#                                                                              #
#                                                         :::      ::::::::    #
#    Makefile                                           :+:      :+:    :+:    #
#                                                     +:+ +:+         +:+      #
#    By: law <law@student.42.fr>                    +#+  +:+       +#+         #
#                                                 +#+#+#+#+#+   +#+            #
#    Created: 2026/10/06 13:49:28 by notjustlaw        #+#    #+#              #
#    Updated: 2026/11/02 11:38:16 by law              ###   ########.fr        #
#                                                                              #
# **************************************************************************** #

NAME		= ircserv

CXX			= c++

CXXFLAGS	= -Wall -Wextra -Werror -std=c++98

CPPFLAGS 	= -Iinclude

HDR 		= include/IRC.hpp \
				include/Parsing.hpp \
				include/Server.hpp \
				include/Client.hpp \
				include/Channel.hpp \
				include/Terminal.hpp

SRC 		= src/main.cpp \
				src/Parsing.cpp \
				src/server/Server.cpp \
				src/server/ServerUtils.cpp \
				src/state/Client.cpp \
				src/state/Channel.cpp \
				src/commands/Registration.cpp \
				src/commands/MembershipCommands.cpp \
				src/commands/ChannelSettings.cpp \
				src/commands/Messaging.cpp \
				src/commands/CommandParser.cpp

OBJ			= $(SRC:.cpp=.o)



all: $(NAME)

$(NAME): $(HDR) $(OBJ)
	$(CXX) $(CXXFLAGS) $(OBJ) -o $(NAME)

$(OBJ): $(HDR)

clean:
	rm -f $(OBJ)

fclean: clean
	rm -f $(NAME)

re: fclean all

test: $(NAME)
	python3 tests/test_irc.py

stress: $(NAME)
	python3 tests/stress_irc.py

.PHONY: all clean fclean re test stress
