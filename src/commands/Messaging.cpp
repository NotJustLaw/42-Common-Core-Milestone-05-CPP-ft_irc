#include "Server.hpp"

bool Server::reservePrivmsg(Client &client,
	const std::vector<std::string> &targets, const std::string &text)
{
	std::map<int, std::size_t> required;
	for (std::size_t i = 0; i < targets.size(); ++i)
	{
		if (targets[i].empty())
			continue;
		Channel *channel = findChannel(targets[i]);
		Client *target = findClientByNickname(targets[i]);
		if (channel != NULL && channel->hasMember(client.getFd()))
		{
			std::size_t length = 1 + clientPrefix(client).size() + 9
				+ targets[i].size() + 2 + text.size() + 2;
			if (length > 512) length = 512;
			const std::vector<int> &members = channel->getMembers();
			for (std::size_t j = 0; j < members.size(); ++j)
				if (members[j] != client.getFd())
					required[members[j]] += length;
		}
		else if (target != NULL)
		{
			std::size_t length = 1 + clientPrefix(client).size() + 9
				+ target->getNickname().size() + 2 + text.size() + 2;
			if (length > 512) length = 512;
			required[target->getFd()] += length;
		}
	}
	// Reserve every recipient before sending, so retries cannot duplicate a fan-out.
	for (std::map<int, std::size_t>::const_iterator it = required.begin();
		it != required.end(); ++it)
	{
		if (it->second > 64 * 1024)
		{
			sendTo(client, ":ircserv 407 " + client.getNickname()
				+ " * :Too many targets\r\n");
			return false;
		}
		std::map<int, Client *>::iterator recipient = _clients.find(it->first);
		if (recipient != _clients.end()
			&& !recipient->second->canQueueOutput(it->second))
		{
			client.blockOn(it->first, it->second);
			return false;
		}
	}
	return true;
}

void Server::handlePrivmsg(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 411 " + nicknameOrAsterisk(client)
			+ " :No recipient given (PRIVMSG)\r\n");
		return;
	}
	if (args.size() < 2 || args[1].empty())
	{
		sendTo(client, ":ircserv 412 " + nicknameOrAsterisk(client)
			+ " :No text to send\r\n");
		return;
	}

	std::vector<std::string> targets = splitList(args[0]);
	if (!reservePrivmsg(client, targets, args[1]))
		return;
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
