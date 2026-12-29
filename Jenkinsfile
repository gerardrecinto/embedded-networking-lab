// SPDX-License-Identifier: MIT
// Same lanes as GitHub Actions for a Jenkins agent with Docker. Module and Wi-Fi
// tests stay out: they need a throwaway VM, not a shared agent.
pipeline {
    agent { label 'docker' }
    options { timeout(time: 45, unit: 'MINUTES') }
    stages {
        stage('image') { steps { sh 'make docker-image' } }
        stage('test') { steps { sh 'make docker-test' } }
        stage('scenarios') { steps { sh 'make docker-scenarios' } }
        stage('lint') { steps { sh 'make docker-lint' } }
    }
    post { always { archiveArtifacts artifacts: 'results/**', allowEmptyArchive: true } }
}
