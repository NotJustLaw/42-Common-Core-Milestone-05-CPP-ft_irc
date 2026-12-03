/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: law <law@student.42.fr>                    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/06 13:49:50 by notjustlaw        #+#    #+#             */
/*   Updated: 2026/11/02 12:53:13 by law              ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Parsing.hpp"
#include "Server.hpp"
#include "Terminal.hpp"

#include <iostream>

int main(int argc, char **argv)
{
    if (Parsing::isHelpRequest(argc, argv))
    {
        Parsing::printUsage();
        return 0;
    }

    t_cred *credentials = Parsing::parse(argc, argv);
    if (!credentials)
        return 1;

    try
    {
        Server server(credentials->port, credentials->pass_str);
        server.start();
    }
    catch (const std::exception &e)
    {
        std::cerr << Terminal::colorize("ERROR", Terminal::RED, STDERR_FILENO)
                  << ": " << e.what() << std::endl;
        delete credentials;
        return 1;
    }

    delete credentials;
    return 0;
}
