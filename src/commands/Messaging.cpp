#include "Server.hpp"

void Server::handlePrivmsg(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 411 " + nicknameOrAsterisk(client)
			+ " :No recipient given (PRIVMSG)\r\n");
		return;
	}
	if (args.size() < 2)
	{
		sendTo(client, ":ircserv 412 " + nicknameOrAsterisk(client)
			+ " :No text to send\r\n");
		return;
	}

	std::vector<std::string> targets = splitList(args[0]);
	for (std::size_t i = 0; i < targets.size(); ++i)
	{
		if (targets[i].empty())
			continue;
		if (targets[i][0] == '#' || targets[i][0] == '&')
		{
			Channel *channel = findChannel(targets[i]);
			if (channel == NULL)
			{
				sendTo(client, ":ircserv 401 " + client.getNickname()
					+ " " + targets[i] + " :No such nick/channel\r\n");
				continue;
			}
			if (!channel->hasMember(client.getFd()))
			{
				sendTo(client, ":ircserv 404 " + client.getNickname()
					+ " " + targets[i] + " :Cannot send to channel\r\n");
				continue;
			}

			std::string message = ":" + clientPrefix(client)
				+ " PRIVMSG " + targets[i] + " :" + args[1] + "\r\n";
			sendToChannel(*channel, message, client.getFd());
		}
		else
		{
			Client *target = findClientByNickname(targets[i]);
			if (target == NULL)
			{
				sendTo(client, ":ircserv 401 " + client.getNickname()
					+ " " + targets[i] + " :No such nick/channel\r\n");
				continue;
			}
			sendTo(*target, ":" + clientPrefix(client)
				+ " PRIVMSG " + target->getNickname()
				+ " :" + args[1] + "\r\n");
		}
	}
}
