#ifndef CHANNEL_HPP
# define CHANNEL_HPP

# include <string>
# include <vector>

class Channel
{
private:
	std::string _name;
	std::string _topic;
	std::string _key;
	std::size_t _userLimit;
	bool _inviteOnly;
	bool _topicRestricted;
	std::vector<int> _members;
	std::vector<int> _operators;
	std::vector<int> _invited;

public:
	explicit Channel(const std::string &name);
	~Channel();

	const std::string &getName() const;
	const std::string &getTopic() const;
	const std::string &getKey() const;
	std::size_t getUserLimit() const;
	bool isInviteOnly() const;
	bool isTopicRestricted() const;
	const std::vector<int> &getMembers() const;
	const std::vector<int> &getOperators() const;

	void setTopic(const std::string &topic);
	void setKey(const std::string &key);
	void setUserLimit(std::size_t limit);
	void setInviteOnly(bool enabled);
	void setTopicRestricted(bool enabled);

	void addMember(int fd);
	void removeMember(int fd);
	bool hasMember(int fd) const;
	void addOperator(int fd);
	void removeOperator(int fd);
	bool isOperator(int fd) const;
	void invite(int fd);
	bool isInvited(int fd) const;
	void removeInvitation(int fd);
};

#endif
