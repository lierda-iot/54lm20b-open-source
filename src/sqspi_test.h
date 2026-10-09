#ifndef DZBJ_SQSPI_TEST_H
#define DZBJ_SQSPI_TEST_H

/**
 * Run the sQSPI smoke test once.
 *
 * @return 0 when all controller transactions completed successfully,
 *         or a negative errno value on failure.
 */
int sqspi_test_run(void);

#endif /* DZBJ_SQSPI_TEST_H */
