#include "Server.hpp"

#include <cctype>

bool Server::processLine(Client &client, const std::string &line)
{
	std::string commandLine = line;
	std::string::size_type first = commandLine.find_first_not_of(" ");
	if (first == std::string::npos)
		return false;
	commandLine.erase(0, first);

	std::string::size_type separator = commandLine.find(' ');
	std::string command;
	std::string argumentText;

	if (separator == std::string::npos)
		command = commandLine;
	else
	{
		command = commandLine.substr(0, separator);
		argumentText = commandLine.substr(separator + 1);
	}

	for (std::string::iterator it = command.begin(); it != command.end(); ++it)
		*it = static_cast<char>(std::toupper(static_cast<unsigned char>(*it)));

	std::vector<std::string> args;
	while (!argumentText.empty())
	{
		std::string::size_type start = argumentText.find_first_not_of(" ");
		if (start == std::string::npos)
			break;
		argumentText.erase(0, start);

		if (argumentText[0] == ':')
		{
			args.push_back(argumentText.substr(1));
			argumentText.clear();
		}
		else
		{
			std::string::size_type end = argumentText.find(' ');
			if (end == std::string::npos)
			{
				args.push_back(argumentText);
				argumentText.clear();
			}
			else
			{
				args.push_back(argumentText.substr(0, end));
				argumentText.erase(0, end + 1);
			}
		}
	}

	if (!client.isRegistered()
		&& command != "PASS"
		&& command != "NICK"
		&& command != "USER"
		&& command != "PING"
		&& command != "QUIT")
	{
		sendTo(client, ":ircserv 451 " + nicknameOrAsterisk(client)
			+ " :You have not registered\r\n");
		return false;
	}

	if (command == "PASS")
		handlePass(client, args);
	else if (command == "NICK")
		handleNick(client, args);
	else if (command == "USER")
		handleUser(client, args);
	else if (command == "PING")
		handlePing(client, args);
	else if (command == "JOIN")
		handleJoin(client, args);
	else if (command == "PART")
		handlePart(client, args);
	else if (command == "PRIVMSG")
		handlePrivmsg(client, args);
	else if (command == "KICK")
		handleKick(client, args);
	else if (command == "INVITE")
		handleInvite(client, args);
	else if (command == "TOPIC")
		handleTopic(client, args);
	else if (command == "MODE")
		handleMode(client, args);
	else if (command == "QUIT")
		return handleQuit(client, args);
	else
		sendTo(client, ":ircserv 421 " + nicknameOrAsterisk(client)
			+ " " + command + " :Unknown command\r\n");
	return false;
}
