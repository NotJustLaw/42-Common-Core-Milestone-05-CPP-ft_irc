#include "Channel.hpp"

Channel::Channel(const std::string &name)
	: _name(name), _userLimit(0), _inviteOnly(false), _topicRestricted(false)
{}

Channel::~Channel()
{}

const std::string &Channel::getName() const
{
	return _name;
}

const std::string &Channel::getTopic() const
{
	return _topic;
}

const std::string &Channel::getKey() const
{
	return _key;
}

std::size_t Channel::getUserLimit() const
{
	return _userLimit;
}

bool Channel::isInviteOnly() const
{
	return _inviteOnly;
}

bool Channel::isTopicRestricted() const
{
	return _topicRestricted;
}

const std::vector<int> &Channel::getMembers() const
{
	return _members;
}

const std::vector<int> &Channel::getOperators() const
{
	return _operators;
}

void Channel::setTopic(const std::string &topic)
{
	_topic = topic;
}

void Channel::setKey(const std::string &key)
{
	_key = key;
}

void Channel::setUserLimit(std::size_t limit)
{
	_userLimit = limit;
}

void Channel::setInviteOnly(bool enabled)
{
	_inviteOnly = enabled;
}

void Channel::setTopicRestricted(bool enabled)
{
	_topicRestricted = enabled;
}

void Channel::addMember(int fd)
{
	if (!hasMember(fd))
		_members.push_back(fd);
}

void Channel::removeMember(int fd)
{
	for (std::vector<int>::iterator it = _members.begin(); it != _members.end(); ++it)
	{
		if (*it == fd)
		{
			_members.erase(it);
			removeOperator(fd);
			return;
		}
	}
}

bool Channel::hasMember(int fd) const
{
	for (std::vector<int>::const_iterator it = _members.begin(); it != _members.end(); ++it)
		if (*it == fd)
			return true;
	return false;
}

void Channel::addOperator(int fd)
{
	if (hasMember(fd) && !isOperator(fd))
		_operators.push_back(fd);
}

void Channel::removeOperator(int fd)
{
	for (std::vector<int>::iterator it = _operators.begin(); it != _operators.end(); ++it)
	{
		if (*it == fd)
		{
			_operators.erase(it);
			return;
		}
	}
}

bool Channel::isOperator(int fd) const
{
	for (std::vector<int>::const_iterator it = _operators.begin(); it != _operators.end(); ++it)
		if (*it == fd)
			return true;
	return false;
}

void Channel::invite(int fd)
{
	if (!isInvited(fd))
		_invited.push_back(fd);
}

bool Channel::isInvited(int fd) const
{
	for (std::vector<int>::const_iterator it = _invited.begin(); it != _invited.end(); ++it)
		if (*it == fd)
			return true;
	return false;
}

void Channel::removeInvitation(int fd)
{
	for (std::vector<int>::iterator it = _invited.begin(); it != _invited.end(); ++it)
	{
		if (*it == fd)
		{
			_invited.erase(it);
			return;
		}
	}
}
