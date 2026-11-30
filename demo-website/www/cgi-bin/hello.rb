# Card 1993 bonus: a Ruby script.
# webserv.conf maps .rb to an interpreter that is not installed,
# so the server refuses to start it and answers 500.
puts "Content-Type: text/plain"
puts
puts "If you can read this, someone installed Ruby."
