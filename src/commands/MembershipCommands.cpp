#include "Server.hpp"

#include <memory>

void Server::handleJoin(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " JOIN :Not enough parameters\r\n");
		return;
	}
	if (!client.isRegistered())
	{
		sendTo(client, ":ircserv 451 " + nicknameOrAsterisk(client)
			+ " :You have not registered\r\n");
		return;
	}

	std::vector<std::string> channels = splitList(args[0]);
	std::vector<std::string> keys;
	if (args.size() > 1)
		keys = splitList(args[1]);

	for (std::size_t i = 0; i < channels.size(); ++i)
	{
		std::string name = channels[i];
		if (name.empty() || name.size() > 200
			|| (name[0] != '#' && name[0] != '&')
			|| name.find_first_of(" \a,:") != std::string::npos)
		{
			sendTo(client, ":ircserv 403 " + client.getNickname()
				+ " " + name + " :No such channel\r\n");
			continue;
		}

		Channel *channel = findChannel(name);
		if (channel == NULL)
		{
			std::auto_ptr<Channel> created(new Channel(name));
			_channels.insert(std::make_pair(name, created.get()));
			channel = created.release();
		}
		name = channel->getName();
		if (channel->hasMember(client.getFd()))
			continue;
		if (channel->isInviteOnly() && !channel->isInvited(client.getFd()))
		{
			sendTo(client, ":ircserv 473 " + client.getNickname()
				+ " " + name + " :Cannot join channel (+i)\r\n");
			continue;
		}
		if (!channel->getKey().empty())
		{
			std::string key;
			if (i < keys.size())
				key = keys[i];
			if (key != channel->getKey())
			{
				sendTo(client, ":ircserv 475 " + client.getNickname()
					+ " " + name + " :Cannot join channel (+k)\r\n");
				continue;
			}
		}
		if (channel->getUserLimit() > 0
			&& channel->getMembers().size() >= channel->getUserLimit())
		{
			sendTo(client, ":ircserv 471 " + client.getNickname()
				+ " " + name + " :Cannot join channel (+l)\r\n");
			continue;
		}

		channel->addMember(client.getFd());
		client.joinChannel(name);
		if (channel->getMembers().size() == 1)
			channel->addOperator(client.getFd());

		sendToChannel(*channel, ":" + clientPrefix(client)
			+ " JOIN :" + name + "\r\n", -1);

		if (channel->getTopic().empty())
			sendTo(client, ":ircserv 331 " + client.getNickname()
				+ " " + name + " :No topic is set\r\n");
		else
			sendTo(client, ":ircserv 332 " + client.getNickname()
				+ " " + name + " :" + channel->getTopic() + "\r\n");

		std::string namesPrefix = ":ircserv 353 " + client.getNickname()
			+ " = " + name + " :";
		std::string names = namesPrefix;
		const std::vector<int> &members = channel->getMembers();
		for (std::vector<int>::const_iterator it = members.begin();
			 it != members.end(); ++it)
		{
			std::map<int, Client *>::iterator member = _clients.find(*it);
			if (member == _clients.end())
				continue;
			std::string entry;
			if (channel->isOperator(*it))
				entry += "@";
			entry += member->second->getNickname();
			if (names.size() + entry.size() + 3 > 512)
			{
				sendTo(client, names + "\r\n");
				names = namesPrefix;
			}
			if (names.size() > namesPrefix.size())
				names += " ";
			names += entry;
		}
		names += "\r\n";
		sendTo(client, names);
		sendTo(client, ":ircserv 366 " + client.getNickname()
			+ " " + name + " :End of /NAMES list\r\n");
		channel->removeInvitation(client.getFd());
	}
}

void Server::handlePart(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " PART :Not enough parameters\r\n");
		return;
	}

	std::string reason;
	if (args.size() > 1)
		reason = args[1];

	std::vector<std::string> channels = splitList(args[0]);
	for (std::size_t i = 0; i < channels.size(); ++i)
	{
		Channel *channel = findChannel(channels[i]);
		if (channel == NULL || !channel->hasMember(client.getFd()))
		{
			sendTo(client, ":ircserv 442 " + client.getNickname()
				+ " " + channels[i] + " :You're not on that channel\r\n");
			continue;
		}

		std::string name = channel->getName();
		std::string message = ":" + clientPrefix(client) + " PART " + name;
		if (!reason.empty())
			message += " :" + reason;
		message += "\r\n";
		sendToChannel(*channel, message, -1);
		channel->removeMember(client.getFd());
		client.leaveChannel(name);
		if (channel->getMembers().empty())
		{
			delete channel;
			_channels.erase(name);
		}
	}
}

void Server::handleKick(Client &client, const std::vector<std::string> &args)
{
	if (args.size() < 2)
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " KICK :Not enough parameters\r\n");
		return;
	}

	Channel *channel = findChannel(args[0]);
	if (channel == NULL)
	{
		sendTo(client, ":ircserv 403 " + client.getNickname()
			+ " " + args[0] + " :No such channel\r\n");
		return;
	}
	if (!channel->hasMember(client.getFd()))
	{
		sendTo(client, ":ircserv 442 " + client.getNickname()
			+ " " + args[0] + " :You're not on that channel\r\n");
		return;
	}
	if (!channel->isOperator(client.getFd()))
	{
		sendTo(client, ":ircserv 482 " + client.getNickname()
			+ " " + args[0] + " :You're not channel operator\r\n");
		return;
	}

	Client *target = findClientByNickname(args[1]);
	if (target == NULL || !channel->hasMember(target->getFd()))
	{
		sendTo(client, ":ircserv 441 " + client.getNickname()
			+ " " + args[1] + " " + args[0]
			+ " :They aren't on that channel\r\n");
		return;
	}

	std::string reason = client.getNickname();
	if (args.size() > 2)
		reason = args[2];
	std::string message = ":" + clientPrefix(client) + " KICK "
		+ args[0] + " " + target->getNickname() + " :" + reason + "\r\n";
	sendToChannel(*channel, message, -1);
	channel->removeMember(target->getFd());
	target->leaveChannel(channel->getName());
	if (channel->getMembers().empty())
	{
		_channels.erase(channel->getName());
		delete channel;
	}
}

void Server::handleInvite(Client &client, const std::vector<std::string> &args)
{
	if (args.size() < 2)
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " INVITE :Not enough parameters\r\n");
		return;
	}

	Client *target = findClientByNickname(args[0]);
	if (target == NULL)
	{
		sendTo(client, ":ircserv 401 " + client.getNickname()
			+ " " + args[0] + " :No such nick/channel\r\n");
		return;
	}

	Channel *channel = findChannel(args[1]);
	if (channel == NULL)
	{
		sendTo(client, ":ircserv 403 " + client.getNickname()
			+ " " + args[1] + " :No such channel\r\n");
		return;
	}
	if (!channel->hasMember(client.getFd()))
	{
		sendTo(client, ":ircserv 442 " + client.getNickname()
			+ " " + args[1] + " :You're not on that channel\r\n");
		return;
	}
	if (!channel->isOperator(client.getFd()))
	{
		sendTo(client, ":ircserv 482 " + client.getNickname()
			+ " " + args[1] + " :You're not channel operator\r\n");
		return;
	}
	if (channel->hasMember(target->getFd()))
	{
		sendTo(client, ":ircserv 443 " + client.getNickname()
			+ " " + target->getNickname() + " " + args[1]
			+ " :is already on channel\r\n");
		return;
	}

	channel->invite(target->getFd());
	sendTo(client, ":ircserv 341 " + client.getNickname()
		+ " " + target->getNickname() + " " + args[1] + "\r\n");
	sendTo(*target, ":" + clientPrefix(client) + " INVITE "
		+ target->getNickname() + " :" + args[1] + "\r\n");
}

bool Server::handleQuit(Client &client, const std::vector<std::string> &args)
{
	std::string reason = "Client Quit";
	if (!args.empty())
		reason = args[0];
	client.setQuitReason(reason);
	return true;
}
