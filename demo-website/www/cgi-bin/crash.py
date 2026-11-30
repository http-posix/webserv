# Card 1999, test 3: crashes before printing any header.
# Python writes the error to stderr, stdout stays empty -> the server answers 502.
print(1 / 0)
