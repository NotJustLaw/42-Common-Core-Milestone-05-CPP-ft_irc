#include "Server.hpp"

std::string Server::nicknameOrAsterisk(const Client &client) const
{
	if (client.getNickname().empty())
		return "*";
	return client.getNickname();
}

void Server::sendTo(Client &client, const std::string &message)
{
	client.appendOutput(message);
}

std::string Server::clientPrefix(const Client &client) const
{
	std::string prefix = client.getNickname();
	prefix += "!";
	if (client.getUsername().empty())
		prefix += "unknown";
	else
		prefix += client.getUsername();
	prefix += "@ircserv";
	return prefix;
}

Client *Server::findClientByNickname(const std::string &nickname)
{
	for (std::map<int, Client *>::iterator it = _clients.begin();
		 it != _clients.end(); ++it)
	{
		if (it->second->getNickname() == nickname)
			return it->second;
	}
	return NULL;
}

Channel *Server::findChannel(const std::string &name)
{
	for (std::map<std::string, Channel *>::iterator it = _channels.begin();
		 it != _channels.end(); ++it)
	{
		if (it->second->getName() == name)
			return it->second;
	}
	return NULL;
}

void Server::sendToChannel(Channel &channel, const std::string &message, int excludeFd)
{
	const std::vector<int> &members = channel.getMembers();
	for (std::vector<int>::const_iterator it = members.begin();
		 it != members.end(); ++it)
	{
		if (*it == excludeFd)
			continue;
		std::map<int, Client *>::iterator clientIt = _clients.find(*it);
		if (clientIt != _clients.end())
			sendTo(*clientIt->second, message);
	}
}

std::vector<std::string> Server::splitList(const std::string &value) const
{
	std::vector<std::string> result;
	std::string::size_type start = 0;

	while (start < value.length())
	{
		std::string::size_type end = value.find(',', start);
		if (end == std::string::npos)
		{
			result.push_back(value.substr(start));
			break;
		}
		result.push_back(value.substr(start, end - start));
		start = end + 1;
	}
	return result;
}
