/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Parsing.hpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: pde-alme <pde-alme@student.42lisboa.com>   +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/06 20:05:27 by pde-alme          #+#    #+#             */
/*   Updated: 2026/10/06 20:05:30 by pde-alme         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef PARSING_HPP
# define PARSING_HPP

# include <cstdlib>
# include <exception>
# include "IRC.hpp"

/* Static "Parsing" class that will house every parsing-related function.
 */
class Parsing
{
    class InvalidArgsException : public std::exception { public: const char *what(void) const throw(); };
    class InvalidPortException : public std::exception { public: const char *what(void) const throw(); };
    class InvalidPassException : public std::exception { public: const char *what(void) const throw(); };

    private:
        Parsing();
        ~Parsing();
        static void     countArgs(int argc) throw(InvalidArgsException);
        static void     checkPort(char **argv) throw(InvalidPortException);
        static void     checkPass(char **argv) throw(InvalidPassException);
        static t_cred   *buildCred(char **argv) throw(std::bad_alloc);

    public:
        static bool     isHelpRequest(int argc, char **argv);
        static void     printUsage();
        static t_cred   *parse(int argc, char **argv);
};

#endif
