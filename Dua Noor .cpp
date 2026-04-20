#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <queue>
#include <unordered_map>
#include <map>
#include <algorithm>
#include <iomanip>
using namespace std;

// ========== DATA MODELS ==========
class Doctor {
public:
    int id;
    string name;
    string specialization; // Cardiology, Ortho, General
    string shift; // Morning, Evening, Night
    bool isAvailable;
    int patientsHandled;

    Doctor() : id(0), isAvailable(true), patientsHandled(0) {}

    string toCSV() const {
        return to_string(id) + "," + name + "," + specialization + "," + shift + "," +
               to_string(isAvailable) + "," + to_string(patientsHandled);
    }

    static Doctor fromCSV(const string& line) {
        Doctor d;
        stringstream ss(line);
        string token;
        getline(ss, token, ','); d.id = stoi(token);
        getline(ss, d.name, ',');
        getline(ss, d.specialization, ',');
        getline(ss, d.shift, ',');
        getline(ss, token, ','); d.isAvailable = stoi(token);
        getline(ss, token, ','); d.patientsHandled = stoi(token);
        return d;
    }
};

class Patient {
public:
    int id;
    string name;
    int age;
    string disease;
    int severity; // 1-10, 8+ is critical
    string arrivalTime;
    int assignedDoctorID;
    string status; // Waiting, Admitted, Discharged

    Patient() : id(0), severity(1), assignedDoctorID(-1), status("Waiting") {}

    bool isCritical() const { return severity >= 8; }

    string toCSV() const {
        return to_string(id) + "," + name + "," + to_string(age) + "," + disease + "," +
               to_string(severity) + "," + arrivalTime + "," + to_string(assignedDoctorID) + "," + status;
    }
};

// ========== PRIORITY COMPARATOR ==========
// Higher severity first. If same severity, lower ID = came first
struct PatientComparator {
    bool operator()(const Patient& a, const Patient& b) {
        if (a.severity!= b.severity) return a.severity < b.severity; // max-heap on severity
        return a.id > b.id; // FCFS for same severity
    }
};

// ========== MAIN SYSTEM ==========
class HospitalSystem {
private:
    unordered_map<int, Doctor> doctors; // O(1) lookup by ID
    unordered_map<int, Patient> patients;
    priority_queue<Patient, vector<Patient>, PatientComparator> waitingQueue;
    queue<int> availableDoctors; // IDs of available doctors

    const string DOCTOR_FILE = "doctors.csv";
    const string PATIENT_FILE = "patients.csv";
    const string ROSTER_FILE = "duty_roster.txt";
    const string LOG_FILE = "assignment_log.txt";

public:
    HospitalSystem() { loadAllData(); rebuildQueues(); }

    // ========== 1. RECORD DOCTORS, NURSES, PATIENTS ==========
    void addDoctor() {
        Doctor d;
        cout << "Doctor ID: "; cin >> d.id;
        if (doctors.count(d.id)) { cout << "ID exists!\n"; return; }
        cin.ignore();
        cout << "Name: "; getline(cin, d.name);
        cout << "Specialization: "; getline(cin, d.specialization);
        cout << "Shift (Morning/Evening/Night): "; getline(cin, d.shift);

        doctors[d.id] = d;
        availableDoctors.push(d.id);
        saveDoctors();
        cout << "Dr. " << d.name << " added.\n";
    }

    void addPatient() {
        Patient p;
        cout << "Patient ID: "; cin >> p.id;
        if (patients.count(p.id)) { cout << "ID exists!\n"; return; }
        cin.ignore();
        cout << "Name: "; getline(cin, p.name);
        cout << "Age: "; cin >> p.age; cin.ignore();
        cout << "Disease/Condition: "; getline(cin, p.disease);
        cout << "Severity 1-10 (8+ = Critical): "; cin >> p.severity;
        cout << "Arrival Time (e.g. 14:30): "; cin >> p.arrivalTime;

        patients[p.id] = p;
        waitingQueue.push(p); // Auto-prioritized by severity
        savePatients();
        cout << "Patient added. Priority: " << (p.isCritical()? "CRITICAL" : "Normal") << "\n";
    }

    // ========== 2. DUTY ROSTER SCHEDULING ==========
    void generateDutyRoster() {
        map<string, vector<Doctor>> roster; // Group by shift
        for (auto& pair : doctors) {
            roster[pair.second.shift].push_back(pair.second);
        }

        ofstream file(ROSTER_FILE);
        file << "======= HOSPITAL DUTY ROSTER =======\n";
        file << "Generated: " << __DATE__ << "\n\n";

        for (auto& shiftGroup : roster) {
            file << "--- " << shiftGroup.first << " SHIFT ---\n";
            file << left << setw(6) << "ID" << setw(20) << "Name" << setw(20)
                 << "Specialization" << "Status\n";
            file << string(60, '-') << "\n";

            // Sort by specialization for readability
            sort(shiftGroup.second.begin(), shiftGroup.second.end(),
                [](const Doctor& a, const Doctor& b) { return a.specialization < b.specialization; });

            for (auto& d : shiftGroup.second) {
                file << left << setw(6) << d.id << setw(20) << d.name << setw(20)
                     << d.specialization << (d.isAvailable? "Available" : "Busy") << "\n";
            }
            file << "\n";
        }
        file.close();
        cout << "Roster saved to " << ROSTER_FILE << "\n";
    }

    // ========== 3 & 4 & 5. QUEUE + ASSIGNMENT + PRIORITY ==========
    void processNextPatient() {
        if (waitingQueue.empty()) {
            cout << "No patients waiting.\n";
            return;
        }
        if (availableDoctors.empty()) {
            cout << "No doctors available. Try later.\n";
            return;
        }

        Patient p = waitingQueue.top(); waitingQueue.pop();
        int docID = availableDoctors.front(); availableDoctors.pop();

        Doctor& d = doctors[docID];
        d.isAvailable = false;
        d.patientsHandled++;

        p.assignedDoctorID = docID;
        p.status = "Admitted";
        patients[p.id] = p; // update main record

        // Log the assignment
        ofstream log(LOG_FILE, ios::app);
        log << "Patient " << p.id << " (" << p.name << ") [Severity:" << p.severity << "] -> Dr. "
            << d.name << " (" << d.specialization << ")\n";
        log.close();

        cout << "[ASSIGNED] " << (p.isCritical()? "[CRITICAL] " : "")
             << p.name << " -> Dr. " << d.name << "\n";

        saveDoctors(); savePatients();
    }

    void dischargePatient() {
        int pid; cout << "Enter Patient ID to discharge: "; cin >> pid;
        if (!patients.count(pid)) { cout << "Not found.\n"; return; }

        Patient& p = patients[pid];
        if (p.assignedDoctorID!= -1 && doctors.count(p.assignedDoctorID)) {
            Doctor& d = doctors[p.assignedDoctorID];
            d.isAvailable = true; // Doctor free again
            availableDoctors.push(d.id);
            cout << "Dr. " << d.name << " is now available.\n";
        }
        p.status = "Discharged";
        saveDoctors(); savePatients();
        cout << "Patient " << p.name << " discharged.\n";
    }

    void viewWaitingQueue() {
        if (waitingQueue.empty()) { cout << "Queue empty.\n"; return; }
        cout << "\n====== WAITING QUEUE - Highest Priority First ======\n";
        cout << left << setw(5) << "ID" << setw(15) << "Name" << setw(5) << "Age"
             << setw(8) << "Sev" << setw(20) << "Disease" << "Status\n";
        cout << string(65, '-') << "\n";

        priority_queue<Patient, vector<Patient>, PatientComparator> temp = waitingQueue;
        while (!temp.empty()) {
            Patient p = temp.top(); temp.pop();
            cout << left << setw(5) << p.id << setw(15) << p.name << setw(5) << p.age
                 << setw(8) << p.severity << setw(20) << p.disease
                 << (p.isCritical()? "CRITICAL" : "Normal") << "\n";
        }
    }

    void searchPatient() {
        int id; cout << "Enter Patient ID: "; cin >> id;
        if (!patients.count(id)) { cout << "Not found.\n"; return; }
        Patient p = patients[id];
        cout << "\nID: " << p.id << "\nName: " << p.name << "\nAge: " << p.age
             << "\nDisease: " << p.disease << "\nSeverity: " << p.severity
             << (p.isCritical()? " [CRITICAL]" : "") << "\nStatus: " << p.status;
        if (p.assignedDoctorID!= -1)
            cout << "\nDoctor: " << doctors[p.assignedDoctorID].name;
        cout << "\n";
    }

    // ========== FILE HANDLING ==========
    void saveDoctors() {
        ofstream file(DOCTOR_FILE);
        file << "ID,Name,Specialization,Shift,Available,PatientsHandled\n";
        for (auto& pair : doctors) file << pair.second.toCSV() << "\n";
        file.close();
    }

    void savePatients() {
        ofstream file(PATIENT_FILE);
        file << "ID,Name,Age,Disease,Severity,Arrival,DoctorID,Status\n";
        for (auto& pair : patients) file << pair.second.toCSV() << "\n";
        file.close();
    }

    void loadAllData() {
        ifstream df(DOCTOR_FILE); string line; getline(df, line); // skip header
        while (getline(df, line)) if(!line.empty()) {
            Doctor d = Doctor::fromCSV(line);
            doctors[d.id] = d;
        }
        df.close();

        ifstream pf(PATIENT_FILE); getline(pf, line);
        while (getline(pf, line)) if(!line.empty()) {
            Patient p; stringstream ss(line); string token;
            getline(ss, token, ','); p.id = stoi(token);
            getline(ss, p.name, ',');
            getline(ss, token, ','); p.age = stoi(token);
            getline(ss, p.disease, ',');
            getline(ss, token, ','); p.severity = stoi(token);
            getline(ss, p.arrivalTime, ',');
            getline(ss, token, ','); p.assignedDoctorID = stoi(token);
            getline(ss, p.status, ',');
            patients[p.id] = p;
        }
        pf.close();
    }

    void rebuildQueues() {
        // Rebuild waitingQueue and availableDoctors from loaded data
        while (!waitingQueue.empty()) waitingQueue.pop();
        while (!availableDoctors.empty()) availableDoctors.pop();

        for (auto& pair : patients)
            if (pair.second.status == "Waiting")
                waitingQueue.push(pair.second);

        for (auto& pair : doctors)
            if (pair.second.isAvailable)
                availableDoctors.push(pair.first);
    }
};

// ========== MENU ==========
int main() {
    HospitalSystem hs;
    int choice;
    do {
        cout << "\n========== HOSPITAL MANAGEMENT ==========\n";
        cout << "1. Add Doctor\n2. Add Patient\n3. Process Next Patient [Assign]\n";
        cout << "4. View Waiting Queue\n5. Discharge Patient\n6. Generate Duty Roster\n";
        cout << "7. Search Patient\n0. Exit\nChoice: ";
        cin >> choice;

        switch(choice) {
            case 1: hs.addDoctor(); break;
            case 2: hs.addPatient(); break;
            case 3: hs.processNextPatient(); break;
            case 4: hs.viewWaitingQueue(); break;
            case 5: hs.dischargePatient(); break;
            case 6: hs.generateDutyRoster(); break;
            case 7: hs.searchPatient(); break;
            case 0: cout << "Saving... Goodbye!\n"; break;
            default: cout << "Invalid.\n";
        }
    } while (choice!= 0);
    return 0;
}