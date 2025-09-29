/*
	Original author of the starter code
    Tanzir Ahmed
    Department of Computer Science & Engineering
    Texas A&M University
    Date: 2/8/20
	
	Please include your Name, UIN, and the date below
	Name: Abhitej Devireddy
	UIN: 333009092	
	Date: 9/28/25
*/
#include "common.h"
#include "FIFORequestChannel.h"
#include <sys/time.h>
#include <iomanip>
#include <sys/stat.h>
#include <sys/types.h>

using namespace std;

int main(int argc, char *argv[])
{
    int pid = fork();

    if (pid == 0)
    {
        char* const sv_argv[] = { (char*)"server", nullptr };
        execvp("./server", sv_argv);
    }
    else
    {
        // parent process
        FIFORequestChannel chan("control", FIFORequestChannel::CLIENT_SIDE);

        int c = 0;

        int patient = -1;
        double time = -1;
        int ecg = 0;
        bool newChannel = false;
        string fileName = "";

        int buffercapacity = MAX_MESSAGE;

        // determine what client wants based on what's requested
        while ((c = getopt(argc, argv, "p:t:e:f:cm:")) != -1) { 
            switch (c) {
			// p flag
            case 'p':
                if (optarg) {
                    patient = atoi(optarg);
                } 
                break;
			// t flag
            case 't':
                if (optarg) { 
                    time = atof(optarg); 
                }
                break;
			// e flag
            case 'e':
                if (optarg) {
                    ecg = atoi(optarg);
                }
                break;
			// f flag
            case 'f': 
                if (optarg) {
                    fileName = string(optarg);
                }
                break;
            case 'c':
				// set newChannel boolean to true
                newChannel = true; 
                break;
            case '?':
                EXITONERROR("Invalid Option");
                break;
            case 'm':
                cout << "Changing initiatl buffer capacity of: " << buffercapacity << "..." << endl;
                buffercapacity = atoi(optarg);
                cout << "DONE! New buffer capacity is: " << buffercapacity << endl;
                break;
            }
        }

        // ensure arguments are valid
        if ((time < 0 || time > 59.996) && time != -1)
        {
            EXITONERROR("Invalid time");
        }
        if (ecg < 0 || ecg > 2)
        {
            EXITONERROR("Invalid ecg value");
        }

        // determine whether client wants an individual data point or multiple points
        if (time != -1 && ecg != 0)
        {
            if (patient < 1 || patient > 15)
            {
                EXITONERROR("Invalid patient");
            }
            // make request if values are valid
            datamsg dataPoint(patient, time, ecg);
            chan.cwrite(&dataPoint, sizeof(datamsg));

            double result = 0.0;
            chan.cread(&result, sizeof(double));
            cout << "For person " << patient
                 << ", at time " << fixed << setprecision(3) << time
                 << ", the value of ecg " << ecg
                 << " is " << fixed << setprecision(2) << result << endl;
        }

        // if the client requests multiple data points
        else if (patient != -1)
        {
            if (patient < 1 || patient > 15)
            {
                EXITONERROR("Invalid patient");
            }

            struct timeval start; 
            gettimeofday(&start, NULL);
            double totalTime = 0;
            // iterate through data and save in file
            ofstream myfile;
            mkdir("received", 0777);
            string fileName = "received/x" + to_string(patient) + ".csv";
            myfile.open(fileName);

            for (int i = 0; i < 1000; i++)
            {

                // first ecg column
                datamsg req1(patient, totalTime, 1);
                chan.cwrite(&req1, sizeof(datamsg));

                double received1 = 0.0;
                chan.cread(&received1, sizeof(double));
                myfile << totalTime << "," << received1 << ",";

                // second ecg column
                datamsg req2(patient, totalTime, 2);
                chan.cwrite(&req2, sizeof(datamsg));
                double received2 = 0.0;
                chan.cread(&received2, sizeof(double));
                myfile << received2 << endl;
                totalTime += 0.004;
            }

            struct timeval end;
            gettimeofday(&end, NULL);

            // convert to ms and find difference
            double totalStart = 0;
            double totalEnd = 0;
            totalStart = (double)start.tv_usec + (double)start.tv_sec * 1000000;
            totalEnd = (double)end.tv_usec + (double)end.tv_sec * 1000000;
            cout << "The data exchange performed took: " << totalEnd - totalStart << " microseconds." << endl;
        }

        // handle data transferring
        else if (fileName != "")
        {
            // get length of file
            filemsg getLen(0, 0);
            std::vector<char> initial(sizeof(filemsg) + fileName.size() + 1);
            memcpy(initial.data(), &getLen, sizeof(filemsg));
            memcpy(initial.data() + sizeof(filemsg), fileName.c_str(), fileName.size() + 1);
            chan.cwrite(initial.data(), initial.size());
            __int64_t filelen;
            chan.cread(&filelen, sizeof(__int64_t));
            cout << "File lenght: " << filelen << endl;

            // define output file
            ofstream myfile;
            string file_name = "received/" + fileName;
            myfile.open(file_name, ios::out | ios::binary); 
            struct timeval start;
            if (gettimeofday(&start, NULL) != 0) {
                perror("gettimeofday");
                exit(EXIT_FAILURE);
            } 

            __int64_t offset = 0;
            __int64_t length = filelen;
            std::vector<char> payload(buffercapacity);
            while (length > offset)
            {
                size_t chunk = static_cast<size_t>(min<__int64_t>(buffercapacity, length - offset));
                filemsg segment(offset, chunk);
                std::vector<char> header(sizeof(filemsg) + fileName.size() + 1);
                memcpy(header.data(), &segment, sizeof(filemsg));
                memcpy(header.data() + sizeof(filemsg), fileName.c_str(), fileName.size() + 1);
                chan.cwrite(header.data(), header.size());

                chan.cread(payload.data(), buffercapacity);
                myfile.write(payload.data(), chunk);
                offset += chunk;
            }

            struct timeval end;
            gettimeofday(&end, NULL);

            double totalStart = 0;
            double totalEnd = 0;
            totalStart = (double)start.tv_usec + (double)start.tv_sec * 1000000;
            totalEnd = (double)end.tv_usec + (double)end.tv_sec * 1000000;

            cout << "The data exchange performed took: " << totalEnd - totalStart << " microseconds" << endl;
        }
        else if (newChannel)
        {
            MESSAGE_TYPE n = NEWCHANNEL_MSG;
            chan.cwrite(&n, sizeof(MESSAGE_TYPE));

            std::vector<char> newChan(30);
            chan.cread(newChan.data(), buffercapacity);
            FIFORequestChannel newChannel(newChan.data(), FIFORequestChannel::CLIENT_SIDE);

            // testing new channel functionality
            datamsg testMessage(5, 0.32, 1);
            newChannel.cwrite(&testMessage, sizeof(datamsg));

            double received = 0.0;
            newChannel.cread(&received, sizeof(double));
            cout << "The ecg 1 value for person 5 at time 0.32 was: " << received << endl;

            // close channel
            MESSAGE_TYPE close = QUIT_MSG;
            newChannel.cwrite(&close, sizeof(MESSAGE_TYPE));

        }
        MESSAGE_TYPE m = QUIT_MSG;
        chan.cwrite(&m, sizeof(MESSAGE_TYPE));
        usleep(1000000);
    }
}