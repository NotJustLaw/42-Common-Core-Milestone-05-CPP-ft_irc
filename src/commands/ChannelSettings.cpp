#include "Server.hpp"

#include <limits>
#include <sstream>

static bool parsePositiveLimit(const std::string &text, std::size_t &limit)
{
	if (text.empty())
		return false;

	limit = 0;
	for (std::string::const_iterator it = text.begin(); it != text.end(); ++it)
	{
		if (*it < '0' || *it > '9')
			return false;
		std::size_t digit = static_cast<std::size_t>(*it - '0');
		if (limit > (std::numeric_limits<std::size_t>::max() - digit) / 10)
			return false;
		limit = limit * 10 + digit;
	}
	return limit > 0;
}

void Server::handleTopic(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " TOPIC :Not enough parameters\r\n");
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
	if (args.size() == 1)
	{
		if (channel->getTopic().empty())
			sendTo(client, ":ircserv 331 " + client.getNickname()
				+ " " + args[0] + " :No topic is set\r\n");
		else
			sendTo(client, ":ircserv 332 " + client.getNickname()
				+ " " + args[0] + " :" + channel->getTopic() + "\r\n");
		return;
	}
	if (channel->isTopicRestricted() && !channel->isOperator(client.getFd()))
	{
		sendTo(client, ":ircserv 482 " + client.getNickname()
			+ " " + args[0] + " :You're not channel operator\r\n");
		return;
	}
	channel->setTopic(args[1]);
	sendToChannel(*channel, ":" + clientPrefix(client) + " TOPIC "
		+ args[0] + " :" + args[1] + "\r\n", -1);
}

void Server::handleMode(Client &client, const std::vector<std::string> &args)
{
	if (args.empty())
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " MODE :Not enough parameters\r\n");
		return;
	}
	Channel *channel = findChannel(args[0]);
	if (channel == NULL)
	{
		sendTo(client, ":ircserv 403 " + client.getNickname()
			+ " " + args[0] + " :No such channel\r\n");
		return;
	}
	if (args.size() == 2 && (args[1] == "b" || args[1] == "+b"))
	{
		// Irssi queries the ban list while syncing; this server has no bans.
		sendTo(client, ":ircserv 368 " + client.getNickname() + " "
			+ channel->getName() + " :End of channel ban list\r\n");
		return;
	}
	if (args.size() == 1)
	{
		std::string modes = "+";
		std::string parameters;
		if (channel->isInviteOnly())
			modes += "i";
		if (channel->isTopicRestricted())
			modes += "t";
		if (!channel->getKey().empty())
		{
			modes += "k";
			parameters += " " + (channel->hasMember(client.getFd())
				? channel->getKey() : std::string("*"));
		}
		if (channel->getUserLimit() > 0)
		{
			modes += "l";
			std::ostringstream limit;
			limit << channel->getUserLimit();
			parameters += " " + limit.str();
		}
		sendTo(client, ":ircserv 324 " + client.getNickname()
			+ " " + args[0] + " " + modes + parameters + "\r\n");
		return;
	}
	if (!channel->isOperator(client.getFd()))
	{
		sendTo(client, ":ircserv 482 " + client.getNickname()
			+ " " + args[0] + " :You're not channel operator\r\n");
		return;
	}

	std::string modeString = args[1];
	char sign = '+';
	std::size_t validationIndex = 2;
	bool foundMode = false;

	for (std::string::size_type i = 0; i < modeString.length(); ++i)
	{
		char mode = modeString[i];
		if (mode == '+' || mode == '-')
		{
			sign = mode;
			continue;
		}
		foundMode = true;
		if (mode != 'i' && mode != 't' && mode != 'k'
			&& mode != 'o' && mode != 'l')
		{
			sendTo(client, ":ircserv 472 " + client.getNickname()
				+ " " + mode + " :is unknown mode char to me\r\n");
			return;
		}
		if (mode == 'k' || mode == 'o' || (mode == 'l' && sign == '+'))
		{
			if (validationIndex >= args.size())
			{
				sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
					+ " MODE :Not enough parameters\r\n");
				return;
			}
			if (mode == 'k' && args[validationIndex].empty())
			{
				sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
					+ " MODE :Not enough parameters\r\n");
				return;
			}
			if (mode == 'o')
			{
				Client *target = findClientByNickname(args[validationIndex]);
				if (target == NULL || !channel->hasMember(target->getFd()))
				{
					sendTo(client, ":ircserv 441 " + client.getNickname()
						+ " " + args[validationIndex] + " " + args[0]
						+ " :They aren't on that channel\r\n");
					return;
				}
			}
			if (mode == 'l')
			{
				std::size_t limit;
				if (!parsePositiveLimit(args[validationIndex], limit))
				{
					sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
						+ " MODE :Invalid user limit\r\n");
					return;
				}
			}
			++validationIndex;
		}
	}

	if (!foundMode || validationIndex != args.size())
	{
		sendTo(client, ":ircserv 461 " + nicknameOrAsterisk(client)
			+ " MODE :Invalid mode parameters\r\n");
		return;
	}

	std::string message = ":" + clientPrefix(client) + " MODE "
		+ args[0] + " " + modeString;
	for (std::size_t i = 2; i < args.size(); ++i)
		message += " " + args[i];
	message += "\r\n";
	if (message.size() > 512)
	{
		sendTo(client, ":ircserv 461 " + client.getNickname()
			+ " MODE :Mode change too long\r\n");
		return;
	}

	std::size_t parameterIndex = 2;
	sign = '+';
	for (std::string::size_type i = 0; i < modeString.length(); ++i)
	{
		char mode = modeString[i];
		if (mode == '+' || mode == '-')
		{
			sign = mode;
			continue;
		}
		if (mode == 'i')
			channel->setInviteOnly(sign == '+');
		else if (mode == 't')
			channel->setTopicRestricted(sign == '+');
		else if (mode == 'k')
		{
			if (sign == '+')
				channel->setKey(args[parameterIndex++]);
			else
			{
				++parameterIndex;
				channel->setKey("");
			}
		}
		else if (mode == 'o')
		{
			Client *target = findClientByNickname(args[parameterIndex++]);
			if (sign == '+')
				channel->addOperator(target->getFd());
			else
				channel->removeOperator(target->getFd());
		}
		else if (mode == 'l')
		{
			if (sign == '+')
			{
				std::size_t limit;
				parsePositiveLimit(args[parameterIndex++], limit);
				channel->setUserLimit(limit);
			}
			else
				channel->setUserLimit(0);
		}
	}

	sendToChannel(*channel, message, -1);
}
