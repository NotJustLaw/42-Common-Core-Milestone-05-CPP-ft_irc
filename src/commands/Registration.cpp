#include "Server.hpp"

#include <cctype>
#include <set>

bool Server::validNickname(const std::string &nickname) const
{
	if (nickname.empty() || nickname.length() > 9)
		return false;

	unsigned char first = static_cast<unsigned char>(nickname[0]);
	if (!std::isalpha(first) && nickname[0] != '[' &&
		nickname[0] != '\\' && nickname[0] != ']' &&
		nickname[0] != '^' && nickname[0] != '_' &&
		nickname[0] != '`' && nickname[0] != '{' &&
		nickname[0] != '|' && nickname[0] != '}')
		return false;

	for (std::string::const_iterator it = nickname.begin(); it != nickname.end(); ++it)
	{
		unsigned char character = static_cast<unsigned char>(*it);
		if (!std::isalnum(character) && *it != '-' &&
			*it != '[' && *it != '\\' && *it != ']' &&
			*it != '^' && *it != '_' && *it != '`' &&
			*it != '{' && *it != '|' && *it != '}')
			return false;
	}
	return true;
}

bool Server::nicknameExists(const std::string &nickname) const
{
	for (std::map<int, Client *>::const_iterator it = _clients.begin();
		 it != _clients.end(); ++it)
	{
		if (sameIrcName(it->second->getNickname(), nickname))
			return true;
	}
	return false;
}

void Server::handlePass(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " PASS :Not enough parameters\r\n");
		return;
	}
	if (client.isRegistered())
	{
		sendTo(client, ":ircserv 462 " + nicknameOrAsterisk(client)
			+ " :You may not reregister\r\n");
		return;
	}
	if (args[0] == _password)
	{
		client.setPasswordAccepted(true);
		tryRegister(client);
	}
	else
		sendTo(client, ":ircserv 464 " + nicknameOrAsterisk(client)
			+ " :Password incorrect\r\n");
}

void Server::handleNick(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 431 " + nicknameOrAsterisk(client)
			+ " :No nickname given\r\n");
		return;
	}

	std::string nickname = args[0];
	if (!validNickname(nickname))
	{
		sendTo(client, ":ircserv 432 " + nicknameOrAsterisk(client)
			+ " " + nickname + " :Erroneous nickname\r\n");
		return;
	}
	if (nicknameExists(nickname) && !sameIrcName(nickname, client.getNickname()))
	{
		sendTo(client, ":ircserv 433 " + nicknameOrAsterisk(client)
			+ " " + nickname + " :Nickname is already in use\r\n");
		return;
	}

	std::string oldNickname = client.getNickname();
	std::string oldPrefix;
	if (client.isRegistered() && !oldNickname.empty())
		oldPrefix = clientPrefix(client);

	client.setNickname(nickname);
	if (client.isRegistered() && !oldNickname.empty())
	{
		std::string message = ":" + oldPrefix + " NICK :" + nickname + "\r\n";
		sendTo(client, message);
		std::set<int> recipients;
		recipients.insert(client.getFd());

		const std::vector<std::string> &channels = client.getChannels();
		for (std::vector<std::string>::const_iterator channelName =
				 channels.begin();
			 channelName != channels.end(); ++channelName)
		{
			Channel *channel = findChannel(*channelName);
			if (channel == NULL)
				continue;

			const std::vector<int> &members = channel->getMembers();
			for (std::vector<int>::const_iterator member = members.begin();
				 member != members.end(); ++member)
			{
				if (recipients.insert(*member).second)
				{
					std::map<int, Client *>::iterator target =
						_clients.find(*member);
					if (target != _clients.end())
						sendTo(*target->second, message);
				}
			}
		}
	}
	tryRegister(client);
}

void Server::handleUser(Client &client, const std::vector<std::string> &args)
{
	if (args.size() < 4)
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " USER :Not enough parameters\r\n");
		return;
	}
	if (client.isRegistered())
	{
		sendTo(client, ":ircserv 462 " + nicknameOrAsterisk(client)
			+ " :You may not reregister\r\n");
		return;
	}

	client.setUsername(args[0].substr(0, 32)); // Bound prefixes added to outgoing messages.
	client.setHostname(args[1]);
	client.setRealname(args[3]);
	tryRegister(client);
}

void Server::handlePing(Client &client, const std::vector<std::string> &args)
{
	std::string argument;
	if (!args.empty())
		argument = args[0];
	sendTo(client, "PONG ircserv :" + argument + "\r\n");
}

void Server::tryRegister(Client &client)
{
	if (!client.isRegistered() && client.hasAcceptedPassword()
		&& !client.getNickname().empty() && !client.getUsername().empty())
	{
		client.setRegistered(true);
		std::string nickname = client.getNickname();
		sendTo(client, ":ircserv 001 " + nickname
			+ " :Welcome to the IRC server " + nickname + "\r\n");
		sendTo(client, ":ircserv 002 " + nickname
			+ " :Your host is ircserv\r\n");
		sendTo(client, ":ircserv 003 " + nickname
			+ " :This server was created now\r\n");
		sendTo(client, ":ircserv 004 " + nickname
			+ " ircserv 1.0 i tklo\r\n");
		sendTo(client, ":ircserv 375 " + nickname
			+ " :- ircserv Message of the day\r\n");
		sendTo(client, ":ircserv 376 " + nickname
			+ " :End of /MOTD command\r\n");
	}
}
